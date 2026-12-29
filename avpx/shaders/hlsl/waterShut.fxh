// waterShut.fxh: HOW SHUT A SIDE IS FOR THE DRAWING, packed into the read picture's fourth number. Written 2026-12-29 for the AvP port.
// The card's read pass (snowCardRead.psh) writes it, from the step's widths of each side this step and the table's width with nothing moving; the one water
// surface's corners read it (waterSurface.fxh WaterOpenOfNames), so the water stands against a shut door. water_corner_places.h holds these sums line for
// line (AvPxCorner_ShutOfWidths, AvPxCorner_PackShut, AvPxCorner_ShutOfSide), and tests/compiled_shader_rows_test.cpp holds the shaders to it.
// THE PACKING: one number, +x x 64^3 + -x x 64^2 + +z x 64 + -z, each side 0 (open) to 63 (shut): 6 bits a side, every whole number up to 2^24 less 1 exact in
// the read picture's 32-bit numbers. 0 is open, which is what the fourth number holds with no mover, so such a level is drawn as before. (The picture's third
// number is the ghost's mark, which the ground's sums read: snowPools.fxh GhostCells. It is never written or read here.)

#ifndef WATER_SHUT_FXH
#define WATER_SHUT_FXH

static const float kWaterShutSteps = 63.0f;         // a side's steps (water_corner_places.h kAvPxCornerShutSteps)
static const float kWaterShutPack = 64.0f;          // one side's room in the packed number (kAvPxCornerShutPack)
static const float kWaterShutMost = 16777215.0f;    // the most four sides pack (kAvPxCornerShutMost)

// THE FOUR SIDES' SHUT NUMBERS of a place's packed one, 0 to 1 each: x +x, y -x, z +z, w -z. A packed number under 0 or past the most counts as no side shut.
// (The read pass writes them held, so a number that is none does not come here)
float4 WaterShutSides(float packed)
{
    float inside = step(0.0f, packed) * step(packed, kWaterShutMost);
    float held = clamp(packed, 0.0f, kWaterShutMost);
    // (each step down multiplies by one over a power of two, which is exact, and every number here is a whole one under 2^24)
    float plusX = floor(held * (1.0f / 262144.0f));
    float afterPlusX = held - plusX * 262144.0f;
    float minusX = floor(afterPlusX * (1.0f / 4096.0f));
    float afterMinusX = afterPlusX - minusX * 4096.0f;
    float plusZ = floor(afterMinusX * (1.0f / kWaterShutPack));
    float minusZ = afterMinusX - plusZ * kWaterShutPack;

    return saturate(float4(plusX, minusX, plusZ, minusZ) * (1.0f / kWaterShutSteps)) * inside;
}

// HOW SHUT A SIDE IS, from its width now and its width with nothing moving (each the share of the side open to its way, 0 to 1: the Widths picture's layout):
// 1 less now over away, held to 0..1; nothing where the side has no way at all (a wall is no shut door: the corner names its own place there). For a pixel
// shader (the read pass): now and away are held by the caller (a width now that is no number is 0, shut, as the step reads it; one with nothing moving that is
// no number is 0, no way)
float WaterShutOfWidths(float now, float away)
{
    return away > 0.0f ? saturate(1.0f - saturate(now) / max(away, 0.000001f)) : 0.0f;
}

// A PLACE'S PACKED NUMBER (the read picture's fourth), from its four sides' widths now and with nothing moving: +x r, -x g, +z b, -z a, as the Widths picture lays them
float WaterSidesShutPacked(float4 now, float4 away)
{
    float4 shut = float4(WaterShutOfWidths(now.x, away.x), WaterShutOfWidths(now.y, away.y), WaterShutOfWidths(now.z, away.z), WaterShutOfWidths(now.w, away.w));
    float4 steps = floor(shut * kWaterShutSteps + 0.5f);

    return ((steps.x * kWaterShutPack + steps.y) * kWaterShutPack + steps.z) * kWaterShutPack + steps.w;
}

#endif
