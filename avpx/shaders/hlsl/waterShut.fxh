// waterShut.fxh: HOW SHUT A SIDE IS FOR THE DRAWING, packed into the read picture's two spare numbers. Written 2026-12-29 for the AvP port.
// The card's read pass (snowCardRead.psh) writes it, from the step's widths of each side this step and the table's width with nothing moving; the one water
// surface's corners read it (waterSurface.fxh WaterOpenOfNames), so the water stands against a shut door. water_corner_places.h holds these sums line for
// line (AvPxCorner_ShutOfWidths, AvPxCorner_PackShut, AvPxCorner_UnpackShut), and tests/compiled_shader_rows_test.cpp holds the shaders to it.
// THE PACKING: b = +x x 256 + -x, a = +z x 256 + -z, each 0 (open) to 255 (shut): 8 bits a side, exact in the read picture's 32-bit numbers. 0 is open, which is
// what the picture holds with no mover, so such a level is drawn as before.

#ifndef WATER_SHUT_FXH
#define WATER_SHUT_FXH

static const float kWaterShutSteps = 255.0f;   // a side's steps (water_corner_places.h kAvPxCornerShutSteps)
static const float kWaterShutPack = 256.0f;    // two sides in one number (kAvPxCornerShutPack)

// ONE SIDE'S SHUT NUMBER, 0 to 1, of a place's two packed ones: plus 1 for its + side (the first of the two), 0 for its - side. A packed number under 0 or past
// the most two sides pack counts as no side shut. (The read pass writes them held, so a number that is none does not come here)
float WaterShutOfSide(float packed, float plus)
{
    float most = kWaterShutSteps * kWaterShutPack + kWaterShutSteps;
    float inside = step(0.0f, packed) * step(packed, most);
    float held = clamp(packed, 0.0f, most);
    float high = floor(held * (1.0f / kWaterShutPack));   // (1 over a power of two: exact)
    float low = held - high * kWaterShutPack;

    return saturate(lerp(low, high, saturate(plus)) * (1.0f / kWaterShutSteps)) * inside;
}

// HOW SHUT A SIDE IS, from its width now and its width with nothing moving (each the share of the side open to its way, 0 to 1: the Widths picture's layout):
// 1 less now over away, held to 0..1; nothing where the side has no way at all (a wall is no shut door: the corner names its own place there). For a pixel
// shader (the read pass): now and away are held by the caller (a width now that is no number is 0, shut, as the step reads it; one with nothing moving that is
// no number is 0, no way)
float WaterShutOfWidths(float now, float away)
{
    return away > 0.0f ? saturate(1.0f - saturate(now) / max(away, 0.000001f)) : 0.0f;
}

// THE TWO PACKED NUMBERS of a place (its b and a), from its four sides' widths now and with nothing moving: +x r, -x g, +z b, -z a, as the Widths picture lays them
float2 WaterSidesShutPacked(float4 now, float4 away)
{
    float4 shut = float4(WaterShutOfWidths(now.x, away.x), WaterShutOfWidths(now.y, away.y), WaterShutOfWidths(now.z, away.z), WaterShutOfWidths(now.w, away.w));
    float4 steps = floor(shut * kWaterShutSteps + 0.5f);

    return float2(steps.x * kWaterShutPack + steps.y, steps.z * kWaterShutPack + steps.w);
}

#endif
