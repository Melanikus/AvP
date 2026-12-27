// editorBall.psh.glsl: The level editor's Sky Map: one body of the star system drawn as a little ball with the sky's own look (skyBodyLook.fxh), with the depth of its round face.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/editorBall.psh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the editor's Sky Map would show no planets, moons or stars on the OpenGL renderer.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/editorBall.psh.glsl for the effects editorBall (made in avpx/renderer/direct3d9/editor_sky_map.cpp); editorBall (made in avpx/renderer/opengl/render_gl_editor_sky_map.cpp).
// Written 2026-12-16 for the AvP port.
//
// editorBall.psh.glsl: avpx/shaders/hlsl/editorBall.psh in GLSL, for the OpenGL renderer's drawing of the level editor's Sky Map: one body of the star system as a little ball (avpx/renderer/shared/editor_sky_map.h).
// The HLSL file says what the pass draws and why, with every register of it: change a number there and here together.
//
// WHAT DIFFERS FROM THE HLSL, and why:
// - The depth: the HLSL's DEPTH output is gl_FragDepth. Direct3D's depth goes 0 to 1 and so does OpenGL's window depth, and editorBall.vsh.glsl puts the corners' depth there with
//   FromDirect3D, so the sum the HLSL works out (DepthSums, the projection's _33 and _43) is the same number here.
// - clip() is discard.
// - Pictures by register: the HLSL's BodyWrap (s3) is Tex3 and its CloudWrap (s5) Tex5.
// - No AlphaTested: the editor draws its balls with Direct3D's alpha test OFF (avpx/renderer/direct3d9/editor_sky_map.cpp, D3DRS_ALPHATESTENABLE FALSE), and a star's glow has an alpha of 0 on purpose (it only
//   adds light), so the colour goes out as it is.

// lightShapes.fxh: skyBody.fxh's FindTheBodyHere names the surface pictures; nothing of them is read here (a line with that word in it says nothing else: render_gl.cpp, THE RULES FOR A GLSL FILE)
#include "lightShapes.fxh"
#include "skyBody.fxh"
#include "skyBodyLook.fxh"

uniform vec4 Ball;         // register(c8): .xyz the ball's middle in the camera's view, in millimetres (the eye at 0, 0, 0). .w its radius
uniform vec4 DepthSums;    // register(c9): .x and .y the projection's depth: a place in the view at z is at x + y / z (d3d.matProjection's _33 and _43)
uniform vec4 Part;         // register(c10): .x 0 for the ball's disc, 1 for a star's glow round it
uniform vec4 Extra;        // register(c11): a planet's or a moon's air: .rgb its clear sky's colour, 0 to 1. .w 1 for an air, 0 for none
uniform vec4 WrapMiddle;   // register(c12): where a planet's or a moon's picture and clouds go round it: .xyz the way its middle column faces now, on its face. .w 1 when it wears a picture
uniform vec4 WrapEast;     // register(c13): .xyz a quarter turn east of that, the same way
uniform vec4 AirLoss;      // register(c14): its air: .rgb what one thickness of it takes of red, green and blue; .w what its haze lets through
uniform vec4 Clouds;       // register(c15): its clouds: .rgb their colour, 0 to 1. .w 1 when it has a clouds' picture on s5
uniform vec4 AirMore;      // register(c16): its wind and its haze: .x how far its clouds have gone round it east; .y how bright its haze's halo is, 0 for none
uniform vec4 HaloLook;     // register(c19): its halo: .rgb its colour, .w how far it reaches in its radii
uniform sampler2D Tex3;    // BodyWrap, register(s3): the picture: longitude across, -180 degrees at its left edge; latitude down, the north pole at its top
uniform sampler2D Tex5;    // CloudWrap, register(s5): its clouds' picture, laid out as the picture: how cloudy each place is in its red, 0 to 1

in vec3 vLook;   // the way this pixel looks, in the camera's view (editorBall.vsh.glsl); any length

// Color: the pixel's colour, as the pixel shader gives it.
out vec4 Color;

// main: takes the way the pixel looks; gives the body's look at that place on its disc (or its glow), and the depth of the place where the look meets the ball. Draws nothing (clip) outside what its part (Part.x) is for.
void main()
{
	// which way this pixel looks, how near the body's own way that is, and where that look meets the body's disc (skyBody.fxh.glsl)
	vec3  ray        = normalize(vLook);
	float toward     = dot(ray, BodyWay.xyz);
	vec2  onDisc     = BodyOnDisc(ray, toward);
	float fromMiddle = length(onDisc);
	float inside     = InsideTheDisc(fromMiddle);

	// the disc: its pixels only (a planet or a moon draws nothing else). The glow: only the pixels wholly outside the disc, out to its reach
	float disc = step(Part.x, 0.5);
	float keep = (disc > 0.5) ? inside - 0.0001 : min(0.0001 - inside, ((BodyUp.w > 0.5) ? kGlowReach : HaloLook.w) - fromMiddle);

	if (keep < 0.0)
	{
		discard;
	}

	// the body's own look at this place on it (skyBodyLook.fxh.glsl), the disc hiding what is behind it: the glow's alpha is 0, it only adds
	vec4 colour = vec4(BodyLook(onDisc, fromMiddle, inside), inside * disc);

	// ITS PICTURE, ITS AIR, ITS CLOUDS AND ITS HALO
	colour.rgb = BodyWears(colour.rgb, onDisc, fromMiddle, inside, disc, 1.0, WrapMiddle, WrapEast, Tex3, Tex5, Extra, AirLoss, Clouds, AirMore, HaloLook);

	// where the look meets the ball's face: of the two places along it at the ball's radius from its middle, the nearer. Where it misses the ball (its soft edge, and the glow), the place
	// along it nearest the middle
	float along = dot(ray, Ball.xyz);
	float apart = dot(Ball.xyz, Ball.xyz) - along * along;
	float meets = along - sqrt(max(Ball.w * Ball.w - apart, 0.0));

	gl_FragDepth = clamp(DepthSums.x + DepthSums.y / max(ray.z * meets, 1.0), 0.0, 1.0);
	Color = colour;
}
