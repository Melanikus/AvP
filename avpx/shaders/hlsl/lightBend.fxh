// THE SKY BENT ROUND A BLACK HOLE (asked for 2026-12-06: "time-warping distortions"; added for the AvP port), for the hole's pass over the
// screen (lightHole.psh). Include it after lightShapes.fxh, whose Screen and Colours it reads. The game reads this file as it starts, so
// THE SKY BENT ROUND A BLACK HOLE, for the hole's pass over the
// screen (lightHole.psh), which is the only shader that takes it in. Include it after lightShapes.fxh, whose Screen and Colours it reads. The game reads this file as it starts, so
// changing one of these numbers needs no rebuild, only a restart. Nobody has judged them yet.
//
// WHAT IS REAL. A black hole's gravity bends the light that passes it. A look that passes the hole at some distance from its middle is
// turned toward the middle by an amount that goes as one over that distance (the bend of light by a mass, measured at the Sun in 1919:
// twice as much as Newton's sums give). So the sky a pixel shows is not the sky straight along its look but the sky nearer the hole's
// middle, and for a look close to the hole, past the middle, on the far side. A star straight behind the hole shows as a ring round it
// (the Einstein ring), and the sky inside that ring is the sky from the other side, turned over. Lines in the sky are pulled round the
// hole and stretched along the ring. No light comes out of the shadow itself.
//
// WHAT IS PICKED.
//   - Where the ring is, kBendRing shadow radii out. A real hole's ring is farther out the smaller the hole looks: the ring's angle
//     squared is 4 / (3 root 3) times the shadow's angle (both in radians), so a shadow of radius 0.675 degrees (the disc as
//     lightHole.psh draws it at a width of 1) has its ring 8 shadow radii out, 5.5 degrees, and the sky inside it comes from up to 43
//     degrees away, mostly off the screen. Picked: 2, which is the real ring of a hole about 22 degrees across, so everything the bend
//     needs is within 3 shadow radii of the middle, on the screen. The hole as the game draws it (avpx/game/weather-water/sun_light.h, A BLACK HOLE FOR A SUN:
//     a width of 4, or 8 under a shielded air) has its real ring 4.0 shadow radii out, or 2.9: kBendReal at 1 puts it there.
//   - Where the bend ends. Real bending never ends; here it fades out from kBendGoneFrom to kBendGoneAt rings out, where it moves the
//     sky by half a ring or less.
//   - That the sky is behind the hole at all. A real hole is far beyond the air: the air's blue, its clouds, the lattice's banks and
//     the horizon's colours are all in front of it, so nothing real bends them, and in a blue sky its shadow would hardly show. Bending
//     the level's own sky is the look asked for, not the physics, and is said so here.
//
// HOW. The frame as it stood before the hole's pass is on FrameNow (a copy: a picture can't be read while it is drawn on). For each sky
// pixel, the look is moved toward the middle by the bend, the moved look is found on the screen, and the frame copy is read there. The
// pass then puts that colour in place of what the frame has (the pass's blend: what it gives, plus the frame times one less its alpha).
// Where the moved look is off the screen, behind the eye, or on a wall (a wall is near the eye, never behind the hole), the bend fades
// out and the frame's own sky stays. A wall is never bent: only sky pixels come here.

// FrameNow: the frame as it stood before the hole's pass, the same size: smoothed, clamped at its edges. The game makes this copy and
// puts it on sampler 6 before the hole's pass (avpx/renderer/direct3d9/pixel_lights.cpp, avpx/renderer/shared/light_passes.cpp); it is read
// only through tex2Dlod at a place held on the picture (SkyBentByHole), and not at all when strength is 0.
sampler2D FrameNow : register(s6);

// Where a star straight behind the hole shows as a ring, in radii of the shadow (see WHAT IS PICKED)
static const float kBendRing        = 2.0f;

// 0: the ring at kBendRing. 1: the ring where a real hole of the shadow's size has it, kBendRealRing over the shadow's radius in
// radians (as squares of shadow radii). Either way the sums are the same; at 0 the compiler leaves the real one out
static const float kBendReal        = 0.0f;
static const float kBendRealRing    = 0.7698004f;    // 4 / (3 root 3): the ring's angle squared over the shadow's angle

// The bend fades from this many rings out to nothing at the second, and goes no farther
static const float kBendGoneFrom    = 2.0f;
static const float kBendGoneAt      = 4.0f;

// How strong the bend may be asked to be at the most, as times the ring squared: more would only send every look off the screen
static const float kBendStrongest   = 4.0f;

// Where the moved look is near the screen's edge, the bend fades out over this share of the screen, so the frame's own sky comes back
// softly where the copy has nothing to give
static const float kBendEdge        = 0.03f;

// The least each of these is taken as, so no sum below divides by 0: the shadow's radius (radians), how far ahead the moved look
// goes, and how much the view widens. And the least squared length the hole's side may have before another way is taken for it
static const float kBendLeastRadius = 0.0001f;
static const float kBendLeastAhead  = 0.001f;
static const float kBendLeastSide   = 0.000001f;

// How much of the bend there must be for the pass to show its one bent look (ONE LOOK, NOT TWO, in SkyBentByHole); under it, the frame
// stays as it is. At that little pull the bent look is the pixel's own sky to well under a pixel, so the edge doesn't show
static const float kBendLeastShown  = 0.0001f;

// HoleAxes: the hole's two ways across the sky, square to the way to it (toHole, up and east are each one long; the ways given back are too): holeX level with the ground, holeY up the sky. A hole straight overhead
// has no level way from up (the cross of two ways along one line is nothing), so then east is used: it is level, so it is square to up.
void HoleAxes(float3 toHole, float3 up, float3 east, out float3 holeX, out float3 holeY)
{
    float3 side = cross(toHole, up);

    side  = (dot(side, side) > kBendLeastSide) ? side : cross(toHole, east);
    holeX = normalize(side);
    holeY = cross(holeX, toHole);
}

// SkyBentByHole: the sky this pixel shows, bent round the hole. Takes only numbers the game works out itself (no file, no console word
// reaches it); each division in it is held off 0 by one of the kBendLeast numbers or by a max. ray: the pixel's look, one long. towardHole: dot(ray, the way to the hole). holeX and
// holeY: HoleAxes. shadowRadius: the shadow's radius, in radians. slant: how far up the shadow is pushed for each radius across (the
// shadow is drawn slanted; the bend is worked out on the same slant, so its strongest is always at the shadow's edge). strength: how
// strongly the sky is bent, 0 for not at all (and then FrameNow is never shown: it need not be there), 1 for the ring as kBendReal says.
// inShadow: how much of this pixel is the shadow, 0 to 1.
// Gives back what goes in place of the frame here (.rgb) and how much of the frame it takes the place of (.a). bentRay is the look
// moved by the bend, one long, for any sum of the pass's own that should be bent too (inside the shadow it runs to the middle, smoothly).
float4 SkyBentByHole(float3 ray, float towardHole, float3 holeX, float3 holeY, float shadowRadius, float slant, float strength, float inShadow, out float3 bentRay)
{
    // where the look is round the hole, in shadow radii, on the shadow's slant. On the far side of the sky from the hole nothing bends
    float  radius  = max(shadowRadius, kBendLeastRadius);
    float2 raw     = float2(dot(ray, holeX), dot(ray, holeY)) / radius;
    float2 onHole  = float2(raw.x, raw.y + slant * raw.x);
    float  far2    = dot(onHole, onHole);
    float  side    = step(0.0f, towardHole);
    float  ring2   = lerp(kBendRing * kBendRing, kBendRealRing / radius, kBendReal);
    float  ring    = sqrt(ring2);
    float  fade    = (1.0f - smoothstep(kBendGoneFrom * ring, kBendGoneAt * ring, sqrt(far2))) * side;

    // the bend: toward the middle by the ring squared over the distance, as a share of the distance that is the ring squared over the
    // distance squared. Inside the shadow the distance is taken as the shadow's radius, so the share stays finite and the moved look
    // runs smoothly to the middle (no light comes from there: the shadow hides it)
    float  pulled  = clamp(strength, 0.0f, kBendStrongest) * fade * ring2 / max(far2, 1.0f);
    float2 moved   = -onHole * pulled;
    float2 movedRaw = float2(moved.x, moved.y - slant * moved.x);

    // the moved look: the change added to the look itself, so a look with no bend is exactly itself. It always points the hole's way
    // (the change is square to it), so it is never nothing
    bentRay = normalize(ray + (holeX * movedRaw.x + holeY * movedRaw.y) * radius);

    // where the moved look is on the screen: PositionHere (lightShapes.fxh) the other way round, with the half pixel a picture's pixel
    // is read at
    float  ahead   = max(bentRay.z, kBendLeastAhead);
    float2 onView  = bentRay.xy / (ahead * max(Screen.zw, kBendLeastAhead));
    float4 places  = PlacesOfLook(onView);   // .xy where to read, .zw on the view's own box (lightShapes.fxh)
    float  inside  = saturate(min(min(places.z, 1.0f - places.z), min(places.w, 1.0f - places.w)) / kBendEdge) * step(kBendLeastAhead, bentRay.z);

    // the frame there, and whether a wall is there. The place is kept on the picture whatever it is
    float4 there   = float4(saturate(places.xy), 0.0f, 0.0f);
    float3 sky     = tex2Dlod(FrameNow, there).rgb;
    float  wall    = tex2Dlod(Colours, there).a;

    // ONE LOOK, NOT TWO (2026-12-08, asked: "fix the 'cut line' shader issue"): where the bend fades out, 2 to 4 rings out, only
    // the PULL fades (pulled, above), and the one bent look is shown whole: at no pull it is the pixel's own sky, so the sky runs on
    // unbroken. Until now the bent look was mixed with the unbent sky by the same fade, and a line of light crossing that zone showed twice,
    // a second copy beside the first that came and went at the zone's edges. Past the zone (no pull) the pass leaves the frame as it is
    // NOTHING WHERE IT CAN'T SEE (2026-12-08, asked: "part of the ray on top of the accretion disk is not applying the shader"). The
    // copy holds only what the screen shows: where the bent look lands on a wall (a roof in front of the sky behind the hole) or off the
    // screen, there is nothing to show from behind the hole. Until now the pass then left the pixel as the frame has it, and the frame there
    // still held the unbent sky, a beam straight where the lens should have moved it. Now the whole reach of the bend is covered (reach),
    // and only what the bent look truly finds is shown: where it finds nothing, the sky is empty, black under the gold's tenth of a sky
    // ONE LOOK, NOT TWO: where the bend fades out, 2 to 4 rings out, only the PULL fades (pulled, above), and the one bent look is
    // shown whole: at no pull it is the pixel's own sky, so the sky runs on unbroken. (Mixing the bent look with the unbent sky by the
    // same fade would show a line of light crossing that zone twice, a second copy beside the first.) Past the zone (no pull) the pass
    // leaves the frame as it is.
    // NOTHING WHERE IT CAN'T SEE: the copy holds only what the screen shows. Where the bent look lands on a wall (a roof in front of the
    // sky behind the hole) or off the screen, there is nothing to show from behind the hole, and the frame there still holds the unbent sky,
    // a beam straight where the lens should have moved it. So the whole reach of the bend is covered (reach), and only what the bent look
    // truly finds is shown: where it finds nothing, the sky is empty, black under the gold's tenth of a sky
    float  reach   = step(kBendLeastShown, fade) * step(kBendLeastRadius, strength);
    float  shown   = reach * inside * (1.0f - wall);
    float  open    = 1.0f - saturate(inShadow) * side;

    return float4(sky * (shown * open), 1.0f - open * (1.0f - reach));
}
