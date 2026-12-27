// water_film.h: THE WATER ON A FACE. Written 2026-12-24 for the AvP port (the one water surface: the risers, the walls under a brink and the falls
// are faces of the same mesh as the floors' water).
//
// A face holds no water of its own in the field: a riser is lower than a cell, and a wall has no area seen from above. What the field does know is how much water
// goes over the BRINK the face hangs from, each second (the brink's places' own send toward that side, snowCardFlux.psh). In a steady flow what comes over a
// brink is what runs down the face under it, so the water on the face follows from that one number by the step's OWN friction law, turned onto the face:
//
//   THE FILM. The step lets water of depth h run down a slope S no faster than Manning's speed, v = h^(2/3) x sqrt(S) / n (water_step.h
//   AvPxStep_FrictionFlow, in metres and seconds; n the roughness), and never faster than the ceiling. On a face the slope is the face's own (1 when it is
//   upright). The flow q for each mm of brink is h x v, so the film's thickness is that line solved for h:
//       h = (q x n / (10 x sqrt(S))) ^ (3/5)                 (h in mm, q in mm2 a second; the 10 is 1000 mm a metre worked through the powers)
//   and where that film would run faster than the ceiling it is as thick as the ceiling makes it, h = q / ceiling. Both at once: the thicker of the two.
//   Its speed is q / h. By numbers: 1 litre a second over a metre of brink (q 1000) is a film 1.7 mm thick at 0.58 m/s; 100 litres, 27 mm at 3.6 m/s.
//
//   THE THROW. Water that springs free of the brink leaves it at the speed water has at a free edge, where its speed is its own wave's (the critical
//   speed): vc = (q x g) ^ (1/3). It then falls as anything thrown falls: after dropping s it stands vc x sqrt(2 s / g) out from the brink, runs at
//   sqrt(vc x vc + 2 g s), and is as thick as q over that speed. (1 litre a second a metre leaves at 0.21 m/s and stands 0.17 m out after 3 m.)
//
//   CLINGS OR SPRINGS (ours, a named guess to be run): thin water clings to the wall under its brink and thick water springs off it. Told by the depth
//   the water has at the brink (the critical depth, vc x vc / g): it clings whole under kAvPxFilmClingsMm and springs whole past kAvPxFilmSpringsMm, eased
//   between. A brink with no wall under it springs whatever its depth.
//
// The same lines are in avpx/shaders/hlsl/waterFaces.fxh for the vertex shader, which has NO instruction that picks one of two numbers: every line here is
// written without a pick (a hold to a least, never a divide that can meet nothing), so both give the same number. tests/water_film_test.cpp runs these
// against the step's own friction line, and the game compiler's code of the shader's lines is run against these.
//
// HOSTILE NUMBERS (Tao 3): the flow comes from the card's pictures, which are sent and never trusted. A flow that is no number, or under nothing, is no flow:
// no film, no throw. Told by its bits first (real_numbers.h: the game is built with /fp:fast, where a comparison with a none promises nothing).

#ifndef WATER_FILM_H
#define WATER_FILM_H

#include <math.h>

#include "real_numbers.h"
#include "water_step.h"   // kAvPxStepGravity: the one gravity

float const kAvPxFilmLeastSlope = 0.05f;    // the least slope a face's film is worked out for (a face is steep; this only keeps the root off nothing)
float const kAvPxFilmLeastFlow = 0.000001f; // mm2 a second: under this there is no film (and the power's log never meets nothing)
float const kAvPxFilmMostFlow = 1.0e9f;     // mm2 a second: a flow is held to this (a thousand m2 a second over a metre of brink, far past what the step can send), so no sum here can pass what a float holds
float const kAvPxFilmMostFall = 1.0e6f;     // mm: and a fall to this (a kilometre)
float const kAvPxFilmClingsMm = 10.0f;      // (ours, a named guess) water this deep at its brink, or less, clings to the wall under it
float const kAvPxFilmSpringsMm = 30.0f;     // (ours, a named guess) and from this deep it springs free of it

// A flow as the sums take it: nothing for a number that is no number or under nothing, and no more than the most
inline float AvPxFilm_Flow(float flowMm2)
{
	return (IsNaN(flowMm2) || !(flowMm2 > 0.0f)) ? 0.0f : (flowMm2 < kAvPxFilmMostFlow ? flowMm2 : kAvPxFilmMostFlow);
}

// A fall as the sums take it: nothing for a number that is no number or under nothing, and no more than the most
inline float AvPxFilm_Fall(float fallMm)
{
	return (IsNaN(fallMm) || !(fallMm > 0.0f)) ? 0.0f : (fallMm < kAvPxFilmMostFall ? fallMm : kAvPxFilmMostFall);
}

// 0 below a, 1 above b, eased between (the shader's smoothstep)
inline float AvPxFilm_Eased(float a, float b, float v)
{
	float t = (v - a) / (b - a);

	t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
	return t * t * (3.0f - 2.0f * t);
}

// WHAT GOES OVER A BRINK, mm2 a second for each mm of its length: the brink's place's four sends (mm of depth a step toward +x, -x, +z, -z: the step's own
// picture), those of the sides the face's way out (outX, outZ; any length) looks toward, turned from a cell's depth a step into a flow. A send that is no
// number or under nothing is none; a way out of no length, or a step of no length, gives no flow
inline float AvPxFilm_BrinkFlow(float const sends[4], float outX, float outZ, float cellMm, float stepSeconds)
{
	if (IsNaN(outX) || IsNaN(outZ) || IsNaN(cellMm) || !(cellMm > 0.0f) || IsNaN(stepSeconds) || !(stepSeconds > 0.000001f))
	{
		return 0.0f;
	}

	float const length = sqrtf(outX * outX + outZ * outZ);
	float const wayX = outX / (length > 0.0001f ? length : 0.0001f), wayZ = outZ / (length > 0.0001f ? length : 0.0001f);
	float const sides[4] = { wayX > 0.0f ? wayX : 0.0f, wayX < 0.0f ? -wayX : 0.0f, wayZ > 0.0f ? wayZ : 0.0f, wayZ < 0.0f ? -wayZ : 0.0f };
	float over = 0.0f;

	for (int side = 0; side < 4; side++)
	{
		over += ((IsNaN(sends[side]) || !(sends[side] > 0.0f)) ? 0.0f : sends[side]) * sides[side];
	}

	return AvPxFilm_Flow(over * cellMm / stepSeconds);
}

// THE FILM'S THICKNESS, mm: flowMm2 running down a face of this slope (its drop over its length, 0 to 1), with the step's roughness and ceiling
inline float AvPxFilm_Thick(float flowMm2, float slope, float roughness, float speedCapMms)
{
	float const flow = AvPxFilm_Flow(flowMm2);
	float const held = flow > kAvPxFilmLeastFlow ? flow : kAvPxFilmLeastFlow;
	float const s = IsNaN(slope) ? 1.0f : (slope < kAvPxFilmLeastSlope ? kAvPxFilmLeastSlope : (slope > 1.0f ? 1.0f : slope));
	float const n = (IsNaN(roughness) || !(roughness > 0.001f)) ? 0.001f : roughness;
	float const cap = (IsNaN(speedCapMms) || !(speedCapMms > 1.0f)) ? 1.0f : speedCapMms;
	float const byFriction = powf(held * n / (10.0f * sqrtf(s)), 0.6f);
	float const byCeiling = held / cap;
	float const thick = byFriction > byCeiling ? byFriction : byCeiling;

	return flow > kAvPxFilmLeastFlow ? thick : 0.0f;
}

// THE FILM'S SPEED, mm a second: the flow over its thickness (0 with no film)
inline float AvPxFilm_Speed(float flowMm2, float slope, float roughness, float speedCapMms)
{
	float const thick = AvPxFilm_Thick(flowMm2, slope, roughness, speedCapMms);

	return thick > 0.0f ? AvPxFilm_Flow(flowMm2) / thick : 0.0f;
}

// THE SPEED WATER LEAVES A FREE BRINK AT, mm a second: its own wave's there
inline float AvPxFilm_BrinkSpeed(float flowMm2)
{
	float const flow = AvPxFilm_Flow(flowMm2);

	return flow > kAvPxFilmLeastFlow ? cbrtf(flow * kAvPxStepGravity) : 0.0f;
}

// THE DEPTH IT HAS AT THE BRINK, mm
inline float AvPxFilm_BrinkDepth(float flowMm2)
{
	float const speed = AvPxFilm_BrinkSpeed(flowMm2);

	return speed * speed / kAvPxStepGravity;
}

// HOW FAR OUT FROM ITS BRINK thrown water stands after falling fallMm, mm
inline float AvPxFilm_ThrowOut(float flowMm2, float fallMm)
{
	float const fall = AvPxFilm_Fall(fallMm);

	return AvPxFilm_BrinkSpeed(flowMm2) * sqrtf(2.0f * fall / kAvPxStepGravity);
}

// HOW THICK thrown water is after falling fallMm, mm: its flow over the speed it has there (held to the ceiling; nothing with no flow)
inline float AvPxFilm_ThrowThick(float flowMm2, float fallMm, float speedCapMms)
{
	float const flow = AvPxFilm_Flow(flowMm2);
	float const fall = AvPxFilm_Fall(fallMm);
	float const cap = (IsNaN(speedCapMms) || !(speedCapMms > 1.0f)) ? 1.0f : speedCapMms;
	float const leaves = AvPxFilm_BrinkSpeed(flow);
	float const speed = sqrtf(leaves * leaves + 2.0f * kAvPxStepGravity * fall);
	float const held = speed < cap ? speed : cap;

	return flow > kAvPxFilmLeastFlow ? flow / (held > 1.0f ? held : 1.0f) : 0.0f;
}

// HOW MUCH OF IT SPRINGS FREE, 0 (it clings to its wall) to 1: by its depth at the brink; hasWall 0 for a brink with no wall under it (it always springs)
inline float AvPxFilm_Springs(float flowMm2, float hasWall)
{
	float const byDepth = AvPxFilm_Eased(kAvPxFilmClingsMm, kAvPxFilmSpringsMm, AvPxFilm_BrinkDepth(flowMm2));
	float const wall = (IsNaN(hasWall) || !(hasWall > 0.0f)) ? 0.0f : (hasWall > 1.0f ? 1.0f : hasWall);

	return 1.0f - wall * (1.0f - byDepth);
}

// WHERE A FACE'S CORNER STANDS OUT FROM ITS REST PLACE, mm along the face's way out: the film's own thickness while it clings (its top lies that far off
// the wall), the throw as it springs. fallMm: how far the corner lies below its brink (0 on the brink itself, where it is the film's thickness alone)
inline float AvPxFilm_StandsOut(float flowMm2, float fallMm, float slope, float hasWall, float roughness, float speedCapMms)
{
	float const film = AvPxFilm_Thick(flowMm2, slope, roughness, speedCapMms);
	float const thrown = AvPxFilm_ThrowOut(flowMm2, fallMm);
	float const springs = AvPxFilm_Springs(flowMm2, hasWall);

	return film + springs * (thrown > film ? thrown - film : 0.0f);
}

// HOW THICK THE WATER IS AT A FACE'S CORNER, mm (what the pixels see through): the film's while it clings, the thrown sheet's as it springs
inline float AvPxFilm_ThickAt(float flowMm2, float fallMm, float slope, float hasWall, float roughness, float speedCapMms)
{
	float const film = AvPxFilm_Thick(flowMm2, slope, roughness, speedCapMms);
	float const thrown = AvPxFilm_ThrowThick(flowMm2, fallMm, speedCapMms);
	float const springs = AvPxFilm_Springs(flowMm2, hasWall);

	return film + springs * (thrown - film);
}

#endif
