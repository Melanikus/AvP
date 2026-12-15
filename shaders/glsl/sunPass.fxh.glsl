// sunPass.fxh.glsl: the sun's pass over the screen, the part of it that lights the walls, for the OpenGL 3.3 core renderer. Written 2026-12-15
// for the AvP port. It is the part of shaders/sunPass.fxh (HLSL) that SunOnTheSurface needs, line for line, and that file says what every number
// does and why: change it there and here together. lightSun.psh.glsl takes it in, after lightShapes.fxh and sunLook.fxh, which this file uses
// (an included file can't take in another here: render_gl.cpp, THE RULES FOR A GLSL FILE).
//
// WHAT IS NOT HERE YET, held for now: everything sunPass.fxh draws on the sky (the star's disc, its glow, the horizon, the banks of cloud, the
// lattice, a pulsar's jets, the haze: SkyRoundTheStar) and the ring round the star and its mock suns (CrystalsHere), which it lays over the sky
// and over the walls under the open sky alike. Those numbers (c11 to c21) and the cloud picture (s5) are not read here.
//
// WHAT DIFFERS FROM THE HLSL, and why:
// - Names. The HLSL's Picture (c6, the shadow picture's sizes) is PictureSizes here: Picture is lightShapes.fxh.glsl's own function, and GLSL
//   can't give a function and a number one name. Every number here is read from its register, as the game sets them (pixel_lights.cpp,
//   PixelLights_AddSun; light_passes.cpp, LightPasses_AddSun), so the name doesn't move it.
// - Pictures by register: the HLSL's SunPicture (s3) and SkyPicture (s4) are Tex3 and Tex4. Both are read at 1 - v (sunLook.fxh.glsl, SunLookUp).

uniform sampler2D Tex3;   // SunPicture, register(s3): the sun's shadow picture: how far along its ray each spot's first wall is, from 0 to 1
uniform sampler2D Tex4;   // SkyPicture, register(s4): the sky picture: how far down from the level's top each spot's first roof or ground is

// All in the same space as the light list: the camera's (the eye at 0 0 0). See SunLight_ForThisFrame in 3dc/sun_light.cpp.
uniform vec4 SunWay;         // register(c1): .xyz the way TO the sun, one unit long; .w how low the sun is
uniform vec4 SunColour;      // register(c2): .rgb the sun's colour times its strength; .w the shade's share, 0 to 1
uniform vec4 ToPicture[3];   // register(c3): from a place to the shadow picture: across it and down it from 0 to 1, and along the rays
uniform vec4 PictureSizes;   // register(c6): the HLSL's Picture: one texel, a texel in world units, the star's width, "along" in world units
uniform vec4 ToSky[3];       // register(c7): the same three lines, to the sky picture
uniform vec4 Sky;            // register(c10): the same sizes, of the sky picture

// A surface with no direction of its own (NormalHere makes it exactly zero) takes this much of the sun, as if half turned to it.
const float kNoDirectionFacing = 0.5;

// THE SUN ON A SURFACE: how much of the sun's colour the surface drawn at this pixel gets, 0 to 1. screenPlace is the pixel's place on the
// screen, and place its place on the surface pictures (PlaceOnPicture). open is set to how many of sixteen spots round it have the open sky
// above (sunLook.fxh.glsl)
float SunOnTheSurface(vec2 screenPlace, vec4 place, out float open)
{
	vec3 position = PositionHere(screenPlace, Picture(Tex0, place).r);
	vec3 normal   = NormalHere(place);

	float turned = dot(normal, SunWay.xyz);
	float facing = (dot(normal, normal) == 0.0) ? kNoDirectionFacing : clamp(turned, 0.0, 1.0);

	// how many of sixteen spots round this pixel the sun's ray reaches, and how many have the open sky above (sunLook.fxh.glsl)
	float reached = SunReachedSpots(Tex3, ToPicture, PictureSizes, position, normal, facing);
	open          = SkyOpenSpots(Tex4, ToSky, Sky, position, normal);

	// the shade's share under the open sky, and the rest of the sun wherever it is faced and reached, indoors too
	float sunHere = SunColour.w * (open / 16.0) + (1.0 - SunColour.w) * facing * (reached / 16.0);

	return sunHere;
}
