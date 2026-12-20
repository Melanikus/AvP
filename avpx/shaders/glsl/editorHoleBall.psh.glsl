// editorHoleBall.psh.glsl: shaders/editorHoleBall.psh in GLSL, for the OpenGL renderer's drawing of the level editor's Sky Map: a black hole as a little ball (3dc/editor_sky_map.h). Written
// 2026-12-16 for the AvP port. The HLSL file says what the pass draws and why, with every register of it: change a number there and here together. What differs is what editorBall.psh.glsl
// says differs: the depth is gl_FragDepth, clip() is discard, and no AlphaTested (the editor draws with Direct3D's alpha test off; the shadow's alpha is the hole's own and the light's is 0).

// lightShapes.fxh: skyBody.fxh's FindTheBodyHere names the surface pictures; nothing of them is read here (a line with that word in it says nothing else: render_gl.cpp, THE RULES FOR A GLSL FILE)
#include "lightShapes.fxh"
#include "skyBody.fxh"
#include "holeLook.fxh"
#include "holeGas.fxh"

uniform vec4 Ball;        // register(c8): .xyz the ball's middle in the camera's view, in millimetres (the eye at 0, 0, 0). .w its radius
uniform vec4 DepthSums;   // register(c9): .x and .y the projection's depth: a place in the view at z is at x + y / z (d3d.matProjection's _33 and _43)
uniform vec4 Part;        // register(c10): .x 0 for the shadow, 1 for the light round it
uniform vec4 Extra;       // register(c11): .x how far the gas has turned, 0 to under 1. .y the disc's tilt, its rise for one unit across. .z how many times its colour the disc is drawn, less 1.
                          // .w the shadow's radius as a share of the ball's, more than 0 and at most 1

// Where the glow has faded out, in shadow radii: picked, past the gas's outer edge (kGasTo, 5.6); 3dc/editor_sky_map.cpp's square reaches beyond it
const float kGlowEnd = 7.5;

in vec3 vLook;   // the way this pixel looks, in the camera's view (editorBall.vsh.glsl); any length

out vec4 Color;

void main()
{
	// which way this pixel looks, how near the ball's own way that is, and where that look meets its disc, in the ball's radii (skyBody.fxh.glsl)
	vec3  ray    = normalize(vLook);
	float toward = dot(ray, BodyWay.xyz);
	vec2  onBall = BodyOnDisc(ray, toward);

	// the same place round the hole, in shadow radii, with the disc's tilt in it as the sky's. In the editor's view (its up turned over) BodyOnDisc counts across to the left and down the
	// face, a half turn from the sky's, so both numbers are turned back
	float share  = clamp(Extra.w, 0.01, 1.0);
	vec2  onHole = -onBall / share;
	onHole.y += Extra.y * onHole.x;

	// the hole's own look here (holeLook.fxh.glsl); every look at the ball is toward it
	HoleLook hole = HoleLookAt(onHole, 1.0, Extra.x, Extra.z);
	float    fade = 1.0 - smoothstep(kGasTo, kGlowEnd, length(onHole));

	// the shadow: its pixels only. The light: every pixel it reaches
	float shadow = step(Part.x, 0.5);
	float keep   = (shadow > 0.5) ? hole.inShadow - 0.0001 : 1.0;

	if (keep < 0.0)
	{
		discard;
	}

	// the shadow hides what is behind it, black; the light only adds, in the gas's colours times the hole's (BodyColour)
	vec4 colour = (shadow > 0.5) ? vec4(0.0, 0.0, 0.0, hole.inShadow) : vec4(BodyColour.rgb * HoleGasColour(hole.onDisc) * (hole.disc * fade), 0.0);

	// where the look meets the shadow's ball: of the two places along it at the shadow's radius from its middle, the nearer. Where it misses (the shadow's soft edge, and the light round it),
	// the place along it nearest the middle
	float radius = Ball.w * share;
	float along  = dot(ray, Ball.xyz);
	float apart  = dot(Ball.xyz, Ball.xyz) - along * along;
	float meets  = along - sqrt(max(radius * radius - apart, 0.0));

	gl_FragDepth = clamp(DepthSums.x + DepthSums.y / max(ray.z * meets, 1.0), 0.0, 1.0);
	Color = colour;
}
