// water_on_steps.h: WATER ON A STEP'S SIDE, as plain sums. Written 2026-12-23 for the AvP port (the rain and snow proof of concept).
//
// The ground's mesh joins two floors across a step with a skirt, a face standing up the step's side (flood_snow_view.h JoinSteps). The ground's pixel shader
// (avpx/shaders/hlsl/floodSnowSnow.psh, WATER ON A STEP'S SIDE RUNS DOWN IT, AND IS NO MIRROR; its comment says why) tells such a face from a floor by the face's
// own normal as it is drawn, and gives the water on it the face's normal and a flow down the face. That file is the one that draws. This one has THE SAME SUMS
// for a test to run (tests/water_on_steps_test.cpp), and the numbers the two share. Whoever changes one changes the other.
// y grows down, as in the level: a floor's normal is (0, -1, 0). Nothing of the game is in here.

#ifndef WATER_ON_STEPS_H
#define WATER_ON_STEPS_H

#include <math.h>

float const kAvPxUprightFrom = 0.5f;      // the up share of a drawn face's normal under which the water on it starts to be water on a wall (60 degrees from flat)
float const kAvPxUprightWhole = 0.26f;    // and under which it is wholly that (75 degrees)
float const kAvPxUprightSlides = 3.0f;    // ripples a cycle the water slides down a step's side
float const kAvPxUprightStrength = 0.85f; // how strongly it ripples there

// How much a face is a step's side: 0 a floor (or the sloping sheet deep water rides down a stair as), 1 upright; normalY: the y of the face's own normal, a unit
// vector, either way round
inline float AvPxOnSteps_Upright(float normalY)
{
	float const up = fabsf(normalY);
	float t = (up - kAvPxUprightWhole) / (kAvPxUprightFrom - kAvPxUprightWhole);

	t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);

	return 1.0f - t * t * (3.0f - 2.0f * t);
}

// The way down a face, laid in the face: out[3] a unit vector. normal[3]: the face's own, a unit vector. A face lying flat has no way down: out is then 0, 0, 0
// divided by the guard, which is 0, 0, 0 (the shader blends it in by the upright share, 0 there)
inline void AvPxOnSteps_DownTheFace(float const normal[3], float out[3])
{
	float const down[3] = { 0.0f - normal[0] * normal[1], 1.0f - normal[1] * normal[1], 0.0f - normal[2] * normal[1] };
	float const length = sqrtf(down[0] * down[0] + down[1] * down[1] + down[2] * down[2]);
	float const over = length > 0.0001f ? length : 0.0001f;

	out[0] = down[0] / over;
	out[1] = down[1] / over;
	out[2] = down[2] / over;
}

// The face's normal turned toward the eye: out[3]. toEye[3]: from the place to the eye
inline void AvPxOnSteps_TowardTheEye(float const normal[3], float const toEye[3], float out[3])
{
	float const side = normal[0] * toEye[0] + normal[1] * toEye[1] + normal[2] * toEye[2] < 0.0f ? -1.0f : 1.0f;

	out[0] = normal[0] * side;
	out[1] = normal[1] * side;
	out[2] = normal[2] * side;
}

#endif
