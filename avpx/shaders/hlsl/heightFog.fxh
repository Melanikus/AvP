// heightFog.fxh: HOW MUCH FOG LIES BETWEEN TWO POINTS, in one place. Written 2026-12-22 for the AvP port (the rain and snow proof of concept).
//
// Asked for in these words: "thick fog starting on the last 10% up of the module and covering the sky to hide that our snow really starts at the top of
// the module, which is ok and AVPish, dense fog on top low fog horizontally", and "3d fog don't give me some face fade". So the fog is a real amount of
// fog along the line from the eye to what is seen, whatever is seen: thick where that line passes through the top of the module, thin along the ground.
//
// The fog's density at a height y (world mm; y grows down, so up is less y), under a ceiling C (the module's top) with a layer L (a tenth of the module's
// height) under it:
//     density(y) = low + top                         above the ceiling (y < C): the whole top layer's strength, so the sky behind it is hidden
//     density(y) = low + top * exp(-(y - C) / s)     under it, s = L / 3: thick at the ceiling, about a twentieth of that L below
// with top = strength / L, so that going straight up through the whole layer always gives the same amount of fog, whatever the module's height: a
// little under a third of the strength (strength / 3 x (1 - exp(-3)), which is 0.317 x strength). The amount of fog along a line of length d from height y0 to y1 is the sum of that density along it, worked out exactly (no steps):
//     low * d + top * d / |y1 - y0| * (the integral of the top part over the heights from y0 to y1)
// and what is seen through it keeps exp(-amount) of itself. Every shader that fogs (the fog's own pass over the screen, floodSnowFog.psh, and the
// flakes, snow.vsh) uses this, so the fog over a flake and the fog over the wall behind it are the same sum and cannot disagree.
//
// READ FIRST: HeightFogAmount, the one function a shader calls. HeightFogTopOver is its helper.
// WHAT IT DOES NOT DO: it does not ask whether a place handed in is a number at all. A place that is none gives an amount that is none; the shader
// that calls it must hand in real places. Every division here is held off nothing (the layer is taken as 100 mm at the least, the rise as 20 mm).

#ifndef HEIGHT_FOG_FXH
#define HEIGHT_FOG_FXH

// The sum of the top part of the density (without its strength) over the heights a to b (a <= b, mm): the helper of HeightFogAmount.
// Takes the two heights, the ceiling's height and s, the layer's third (all mm; y grows down). Gives back mm: the heights above the ceiling count
// whole, the heights under it by how much the layer has thinned there
float HeightFogTopOver(float a, float b, float ceiling, float s)
{
    float above = max(0.0f, min(b, ceiling) - a);              // the heights above the ceiling: all of the top layer's strength
    float from = max(a, ceiling);                               // the heights under it: the layer thinning away
    // (the lower end taken no higher than `from`: both powers are then of nothing or less, and where no height lies under the ceiling the two are the same
    // and the sum is nothing by itself. Written "b > from ? the two powers : 0", a vertex shader, which has no instruction that picks one of two and works
    // both out, raised e to more than a number holds for a line wholly above the ceiling (a flake far over a low module's top, seen from inside it): an
    // endless number, and times 0 that is no number at all. tests/compiled_shader_rows_test.cpp runs both shaders' code of it)
    float under = s * (exp(-(from - ceiling) / s) - exp(-(max(b, from) - ceiling) / s));
    return above + under;
}

// The amount of fog along the line from `from` to `to` (world mm), under a ceiling and a layer (mm); low: the fog everywhere, per mm; strength: the top
// layer's, so straight up through the whole layer gives a little under strength / 3 (the top of this file). Gives back a plain number, 0 or more:
// what is seen along that line keeps exp(-amount) of itself. A layer under 100 mm is taken as 100 mm
float HeightFogAmount(float3 from, float3 to, float ceiling, float layer, float low, float strength)
{
    float d = length(to - from);
    float s = max(layer, 100.0f) / 3.0f;
    float top = strength / max(layer, 100.0f);
    float y0 = min(from.y, to.y);
    float y1 = max(from.y, to.y);
    float rise = y1 - y0;

    // the top part: summed over the heights and spread over the line's length; a line that is all but level (under 2 cm of rise, where the sum's two
    // nearly equal parts would lose their digits) takes the density at its middle
    float level = HeightFogTopOver(0.5f * (y0 + y1) - 0.5f, 0.5f * (y0 + y1) + 0.5f, ceiling, s);
    float topAmount = rise > 20.0f ? HeightFogTopOver(y0, y1, ceiling, s) * d / max(rise, 20.0f) : level * d;   // (never divided by nothing: a level line has no rise)
    return low * d + top * topAmount;
}

#endif
