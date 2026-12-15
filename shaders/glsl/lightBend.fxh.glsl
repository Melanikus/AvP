// lightBend.fxh.glsl: THE SKY BENT ROUND A BLACK HOLE, for the hole's pass over the screen, for the OpenGL 3.3 core renderer. Written
// 2026-12-15 for the AvP port. It is shaders/lightBend.fxh (HLSL) line for line, and that file says what is real in the bend and what is
// picked, and what every number does: change a number there and here together. lightHole.psh.glsl takes it in, after lightShapes.fxh, whose
// Screen, PlacesOfLook and Picture it uses.
//
// WHAT DIFFERS FROM THE HLSL, and why:
// - The copy of the frame by register: the HLSL's FrameNow (s6) is Tex6. OpenGL drew the frame it is copied from, so its first row is at the
//   bottom, and it is read through lightShapes.fxh.glsl's Picture, which turns the place over as it does for the surface pictures. The
//   surface pictures' colours (the HLSL's Colours, s2) are Tex2, read the same way.
// - saturate is clamp to 0 and 1, and lerp is mix.

uniform sampler2D Tex6;   // FrameNow, register(s6): the frame as it stood before the hole's pass, the same size: smoothed, clamped at its edges

const float kBendRing        = 2.0;
const float kBendReal        = 0.0;
const float kBendRealRing    = 0.7698004;
const float kBendGoneFrom    = 2.0;
const float kBendGoneAt      = 4.0;
const float kBendStrongest   = 4.0;
const float kBendEdge        = 0.03;
const float kBendLeastRadius = 0.0001;
const float kBendLeastAhead  = 0.001;
const float kBendLeastSide   = 0.000001;
const float kBendLeastShown  = 0.0001;

// The hole's two ways across the sky, square to the way to it: holeX level with the ground, holeY up the sky; east when the hole is straight
// overhead (the HLSL says why)
void HoleAxes(vec3 toHole, vec3 up, vec3 east, out vec3 holeX, out vec3 holeY)
{
	vec3 side = cross(toHole, up);

	side  = (dot(side, side) > kBendLeastSide) ? side : cross(toHole, east);
	holeX = normalize(side);
	holeY = cross(holeX, toHole);
}

// The sky this pixel shows, bent round the hole: what goes in place of the frame here (.rgb) and how much of the frame it takes the place of
// (.a); bentRay is the look moved by the bend, one long. The HLSL says what each of the words is.
vec4 SkyBentByHole(vec3 ray, float towardHole, vec3 holeX, vec3 holeY, float shadowRadius, float slant, float strength, float inShadow, out vec3 bentRay)
{
	// where the look is round the hole, in shadow radii, on the shadow's slant. On the far side of the sky from the hole nothing bends
	float radius = max(shadowRadius, kBendLeastRadius);
	vec2  raw    = vec2(dot(ray, holeX), dot(ray, holeY)) / radius;
	vec2  onHole = vec2(raw.x, raw.y + slant * raw.x);
	float far2   = dot(onHole, onHole);
	float side   = step(0.0, towardHole);
	float ring2  = mix(kBendRing * kBendRing, kBendRealRing / radius, kBendReal);
	float ring   = sqrt(ring2);
	float fade   = (1.0 - smoothstep(kBendGoneFrom * ring, kBendGoneAt * ring, sqrt(far2))) * side;

	// the bend: toward the middle by the ring squared over the distance (the HLSL says why)
	float pulled   = clamp(strength, 0.0, kBendStrongest) * fade * ring2 / max(far2, 1.0);
	vec2  moved    = -onHole * pulled;
	vec2  movedRaw = vec2(moved.x, moved.y - slant * moved.x);

	// the moved look: the change added to the look itself, so a look with no bend is exactly itself
	bentRay = normalize(ray + (holeX * movedRaw.x + holeY * movedRaw.y) * radius);

	// where the moved look is on the screen: PositionHere the other way round, with the half pixel a picture's pixel is read at
	float ahead  = max(bentRay.z, kBendLeastAhead);
	vec2  onView = bentRay.xy / (ahead * max(Screen.zw, vec2(kBendLeastAhead)));
	vec4  places = PlacesOfLook(onView);   // .xy where to read, .zw on the view's own box (lightShapes.fxh)
	float inside = clamp(min(min(places.z, 1.0 - places.z), min(places.w, 1.0 - places.w)) / kBendEdge, 0.0, 1.0) * step(kBendLeastAhead, bentRay.z);

	// the frame there, and whether a wall is there. The place is kept on the picture whatever it is
	vec4  there = vec4(clamp(places.xy, 0.0, 1.0), 0.0, 0.0);
	vec3  sky   = Picture(Tex6, there).rgb;
	float wall  = Picture(Tex2, there).a;

	// ONE LOOK, NOT TWO, and NOTHING WHERE IT CAN'T SEE (the HLSL says both)
	float reach = step(kBendLeastShown, fade) * step(kBendLeastRadius, strength);
	float shown = reach * inside * (1.0 - wall);
	float open  = 1.0 - clamp(inShadow, 0.0, 1.0) * side;

	return vec4(sky * (shown * open), 1.0 - open * (1.0 - reach));
}
