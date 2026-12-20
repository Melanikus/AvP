// editorPulsarBall.psh.glsl: shaders/editorPulsarBall.psh in GLSL, for the OpenGL renderer's drawing of the level editor's Sky Map: the star system's pulsar as a little ball (3dc/editor_sky_map.h).
// Written 2026-12-19 for the AvP port. The HLSL file says what the pass draws and why, with every register of it: change a number there and here together. What differs is what editorBall.psh.glsl
// says differs: the depth is gl_FragDepth, clip() is discard, and no AlphaTested (the editor draws with Direct3D's alpha test off; the glow's and the beams' alpha is 0 on purpose).

// lightShapes.fxh: skyBody.fxh's FindTheBodyHere names the surface pictures; nothing of them is read here (a line with that word in it says nothing else: render_gl.cpp, THE RULES FOR A GLSL FILE)
#include "lightShapes.fxh"
#include "skyBody.fxh"
#include "pulsarLook.fxh"

uniform vec4 Ball;        // register(c8): .xyz the ball's middle in the camera's view, in millimetres (the eye at 0, 0, 0). .w its radius
uniform vec4 DepthSums;   // register(c9): .x and .y the projection's depth: a place in the view at z is at x + y / z (d3d.matProjection's _33 and _43)
uniform vec4 Part;        // register(c10): .x 0 for the ball's disc, 1 for its glow and its beams round it

in vec3 vLook;   // the way this pixel looks, in the camera's view (editorBall.vsh.glsl); any length

out vec4 Color;

void main()
{
	// which way this pixel looks, how near the pulsar's own way that is, and where that look meets its disc (skyBody.fxh); how far toward the eye that spot of the ball is: 1 in the middle, 0 at the rim
	vec3  ray        = normalize(vLook);
	float toward     = dot(ray, BodyWay.xyz);
	vec2  onDisc     = BodyOnDisc(ray, toward);
	float fromMiddle = length(onDisc);
	float inside     = InsideTheDisc(fromMiddle);
	float toEye      = sqrt(clamp(1.0 - fromMiddle * fromMiddle, 0.0, 1.0));

	// the disc: its pixels only. The glow and the beams: only the pixels wholly outside the disc
	float disc = step(Part.x, 0.5);

	if (((disc > 0.5) ? inside - 0.0001 : 0.0001 - inside) < 0.0)
	{
		discard;
	}

	// THE BALL IS DRAWN OVER ITS BEAMS: on its disc no beam shows, its soft edge letting them through as it fades; off it they show whole
	float beamShown = 1.0 - inside;

	// the pulsar's own look at this place (pulsarLook.fxh.glsl), with the cells on its face: without its beams, and their light added where they show. The disc hides what is behind it: the
	// blend is what it gives, plus what is there times one less its alpha. The glow's and beams' alpha is 0
	vec3 noBeams   = PulsarLook(ray, toward, onDisc, fromMiddle, inside, toEye, 1.0, 0.0);
	vec3 withBeams = PulsarLook(ray, toward, onDisc, fromMiddle, inside, toEye, 1.0, SkyUp.w * BodyWay.w);

	vec4 colour = vec4(noBeams + (withBeams - noBeams) * beamShown, inside * disc);

	// where the look meets the ball's face: of the two places along it at the ball's radius from its middle, the nearer. Where it misses the ball (its soft edge, the glow and the beams), the place
	// along it nearest the middle
	float along = dot(ray, Ball.xyz);
	float apart = dot(Ball.xyz, Ball.xyz) - along * along;
	float meets = along - sqrt(max(Ball.w * Ball.w - apart, 0.0));

	gl_FragDepth = clamp(DepthSums.x + DepthSums.y / max(ray.z * meets, 1.0), 0.0, 1.0);
	Color = colour;
}
