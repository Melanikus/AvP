// rain.vsh.glsl: Makes AvPx's rain fall on the card: each drop of every raining room moves down its fixed slanted line by the time alone, thins out far away, and stops at the roof map and at a shut door; drawn white and see-through with pixel.psh.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/rain.vsh, which says the maths and the reasons: the same sums, the drops moved down their columns
// for each pass (Sky.y), thin near the eye (Sky.z) and coloured by the sky the water mirrors (snowLight.fxh kWaterSky and WaterLightThere, their numbers written
// out here). Two things of the HLSL's are not here: RAIN ENDS WHERE IT MEETS THE WATER (OpenGL has no card's water), and Sky.w, which is OpenGL's own (below).
// Without it, AvPx's rain would not be drawn.
// Loaded by avpx/renderer/opengl/render_gl_rain.cpp (the card layer), drawn with rain.psh.glsl.
// Written 2026-12-15 for the AvP port.
//
// Every drop of every raining room lives in one buffer, made once at the level's start: a drop is a fixed slanted line in the world, from where it starts at the level's
// sky, upwind of its landing, to the y it stops at. This moves it down its column by the time alone and draws it as three corners, white, seen through. Far from the
// camera the rain thins out by each drop's rank and fades, so it never ends at a line.

in vec4 Column;   // x and z where the drop starts, at the sky, upwind of its landing; the sky's y; the y it stops at (y grows down)
in vec4 Drop;     // its speed down, in world units a second; its phase, 0 to 1; its rank (0 to 1) plus which corner it is (0, 1 or 2); its drift in x for each unit it falls
in vec3 Door;     // the shut door this drop is under, if any: x the y it stops at on that door, y its slot 1 to 32 (0: none); z its drift in z for each unit it falls

uniform vec4 WorldToView[3];      // the game's ViewMatrix, a line for each of x, y and z
uniform vec4 ProjectionDown[4];   // the game's projection, read down its columns
uniform vec4 Camera;              // the camera's x, y and z in the world; w: the time, in seconds
uniform vec4 Look;                // x: a frame's seconds (the streak's length); y: every drop drawn out to this far; z: none past this far; w: the streak's see-through, 0 to 1
uniform vec4 Doors[32];           // how shut each door is, x: 0 open to 1 shut; slot s is Doors[s - 1]
uniform vec4 Sky;                 // x: the strength of the sky's light on the water, 0 to 1 (card_material.h kAvPxWaterSkyLight); y: how far down its column this
                                  // drawing's drops are moved, as a share of the fall, 0 to 1 (AvPxRain_PassShift); z: a streak's half-width for each unit from the eye
                                  // (kAvPxRainNearWidth; 0 keeps the game's 20 everywhere); w: 1 the rain's colour, the sky the water mirrors; 0 white (the snow, which
                                  // OpenGL draws through here for now, as it always did)

// THE SKY THE WATER MIRRORS and the light there (snowLight.fxh kWaterSky and WaterLightThere, the same numbers): a drop is a little of that mirror falling
const vec3 kWaterSky = vec3(0.50, 0.62, 0.76);

float WaterLightThere(float level, float skyLight)
{
	return (0.40 + 0.60 * level) * mix(0.55, 1.0, skyLight);
}

// vDiffuse: the corner's colour, the game's light on it, handed on to the pixel shader.
out vec4 vDiffuse;
// vSpecular: the corner's glint (its specular colour), handed on to the pixel shader.
out vec4 vSpecular;
// vTexture0: where this corner is on the picture, handed on to the pixel shader.
out vec2 vTexture0;

// main: moves one corner of one drop down its slanted line by the time alone, makes the streak face the camera, leaves out a drop that is far (by its rank), under a shut door or not made, and places the corner on the screen.
void main()
{
	float fall = Column.w - Column.z;                      // more than 0 for a drop that was made
	float speed = max(Drop.x, 1.0);
	float down = fract(Camera.w * speed / max(fall, 1.0) + Drop.y + Sky.y) * fall;
	float corner = floor(Drop.z);
	float rank = fract(Drop.z);

	// Its place now: down its column, drifting in x and z by its slant
	vec3 at = vec3(Column.x + Drop.w * down, Column.z + down, Column.y + Door.z * down);

	// The streak: corner 0 its place a frame ago (up its slant), corners 1 and 2 20 units either side of its place in the line across
	float back = min(speed * Look.x, down);
	float first = 1.0 - step(0.5, corner);
	float second = step(0.5, corner) - step(1.5, corner);
	float third = step(1.5, corner);

	// Drops facing you: the streak's width is across both its fall line and the line to the camera, so it is never seen edge-on. Looking straight along the fall line
	// it is world z, as stock's. The length is held above 0 before dividing and the two are blended, as the HLSL does
	vec3 fallLine = normalize(vec3(Drop.w, 1.0, Door.z));
	vec3 toCamera = Camera.xyz - at;
	vec3 across = cross(fallLine, toCamera);
	float acrossLength = length(across);
	float useAcross = step(0.001 * length(toCamera) + 0.0001, acrossLength);
	vec3 side = mix(vec3(0.0, 0.0, 1.0), across / max(acrossLength, 0.0001), useAcross);
	// A STREAK NEAR THE EYE IS THIN (rain.vsh says why): its half-width is so much for each unit of distance (Sky.z), up to the game's own 20
	float halfWidth = Sky.z > 0.0 ? min(20.0, max(length(toCamera) * Sky.z, 0.5)) : 20.0;
	vec3 here = at + first * vec3(-Drop.w * back, -back, -Door.z * back) + (second - third) * side * halfWidth;

	// Far away, fewer: a drop is drawn only while its rank is under the share for its distance, every one out to Look.y and none past Look.z. Each of its three
	// corners works this out from the same place, so a drop is drawn whole or not at all. Under a door at least half shut a drop is not drawn below the shut door
	float slot = clamp(floor(Door.y + 0.5), 0.0, 32.0);
	int index = int(clamp(slot - 1.0, 0.0, 31.0));
	float shut = slot > 0.5 ? Doors[index].x : 0.0;
	float hidden = (shut >= 0.5 && at.y > Door.x) ? 1.0 : 0.0;

	float away = length(at - Camera.xyz);
	float share = clamp((Look.z - away) / max(Look.z - Look.y, 1.0), 0.0, 1.0);
	bool drawn = rank < share && fall > 0.0 && hidden < 0.5;

	vec4 world = vec4(here, 1.0);
	vec3 view = vec3(dot(world, WorldToView[0]), dot(world, WorldToView[1]), dot(world, WorldToView[2]));
	vec4 onList = vec4(view.x, -view.y, view.z, 1.0);
	vec4 projected = vec4(dot(onList, ProjectionDown[0]), dot(onList, ProjectionDown[1]), dot(onList, ProjectionDown[2]), dot(onList, ProjectionDown[3]));

	// A drop not drawn: all three corners at one place, a triangle of no size, which the card draws nothing of
	gl_Position = FromDirect3D(drawn ? projected : vec4(0.0, 0.0, 0.0, 1.0));
	vDiffuse = vec4(Sky.w > 0.5 ? kWaterSky * WaterLightThere(1.0, clamp(Sky.x, 0.0, 1.0)) : vec3(1.0), Look.w * share);   // (in the open: the level's light there taken as full)
	vSpecular = vec4(0.0);
	vTexture0 = vec2(0.0);
}
