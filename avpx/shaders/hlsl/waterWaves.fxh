// THE WATER'S WAVES, ONE PLACE (added 2026-12-05 for the AvP port): the numbers AvPxWater_DrawOnCard (d3d_render.cpp) gives AvPx's water, and the sums
// that move a corner by them, for both of its vertex shaders: water.vsh (the water as it always was drawn) and lightWater.vsh (the water lit per pixel,
// which needs which way the water faces as well, so it has the waves' slopes here too). One wave, so the lit water and the plain one can never move
// differently. See water.vsh for what the waves are.

// These go straight into these registers: see AvPxWater_DrawOnCard
float4 WorldToView[3]    : register(c0);    // the game's ViewMatrix, a line for each of x, y and z
float4 ProjectionDown[4] : register(c3);    // the game's projection, read down its columns
float4 Tile              : register(c7);    // x, z of the tile's first corner in the world; the squares' size; the surface's y
float4 Reach             : register(c8);    // x, z: how far the surface goes past the tile's first corner (its last corner); z, w: not read
                                            // since 2026-12-05 (stock's two waves' places, now the first two of Waves, below)
float4 Picture           : register(c9);    // x, z: where the tile's first corner lies on the picture, in world units; z, w: stock's UScale, VScale
float4 Colour            : register(c10);   // red, green, blue for the vision mode (0 to 1); w: 16 x the surface's y, inside one turn (4096)
float4 Editor            : register(c11);   // x: 1 in the level editor's flat look (R_SetEditorWater), else 0. Added 2026-12-01 for the AvP port:
                                            // there the water is not deformed, only animated smoothly: the corner's height is the ripples' alone (the editor's
                                            // own dip and a waterfall's foot), while its picture and see-through stay stock's, waves and all, so they move
float4 Ripples[200]      : register(c12);   // x, z from the tile's first corner; the ripple's radius; its amplitude
float4 Height            : register(c212);  // x: the surface's height, its waves and ripples at this times stock's (1 is stock's); y: its FLOOR,
                                            // how far below the surface a trough may go (y is down: a corner's offset is at most this; the
                                            // record's floor_depth, 800 by default). Added 2026-12-04 for the AvP port; y is the floor since 2026-12-05.
                                            // z: its SHARPNESS k, 0.25 to 4 (1 is the sine's own); w: its ring EDGE e, 0 to 1 (0 is today's).
                                            // z and w added 2026-12-05 for the AvP port (the record's sharpness and ring_edge, layout 5)
int    RippleCount       : register(i0);

// THE SEA'S WAVES, ONE LIST (added 2026-12-05 for the AvP port, the first step of the wind's sea): each wave, a sine across the whole surface. x: how
// many of the game's steps its turn moves for each unit along x; y: the same along z; z: its height; w: its turn at the tile's first corner, worked
// out on the processor in 64 bits and kept inside one turn, so the numbers here stay small. With no wind the list is stock's two waves, as they always
// were: (1, 1, 32, x + z + phase) and (1, -2, 16, x - 2z + phase / 2) at the tile's first corner (AvPxWater_DrawOnCard). WaveCount (i1) says how many
float4 Waves[12]         : register(c213);
int    WaveCount         : register(i1);   // how many of Waves the loop reads: 2 with no wind (stock's two), 10 for the wind's sea (avpx_water_card.h WindSea), never more than 12

// THE WIND'S SEA (added 2026-12-05 for the AvP port; avpx_water_card.h WindSea says what its waves are). For each of Waves: x, z: the way it runs,
// one long; z: how far it moves a corner along that way at most (its crest's shape, a Gerstner crest), already at the surface's height; w: 1 where
// the gusts make it rougher and smoother (the chop), else 0. All 0 with no wind
float4 WaveWays[12]      : register(c225);
float4 Wind              : register(c241);  // x: 1 with wind (each wave the plain sine, and the corners moved), 0 with none (stock's two, each bent by
                                            // Shaped, nothing moved); y: how far all the moves can carry a corner sideways
float4 Gusts[2]          : register(c242);  // the gusts' two long slow waves, as Waves are (x, z: steps for each unit; w: the turn at the first corner)
float4 SeaSides          : register(c244);  // the surface's own rectangle, from the tile's first corner: x, z of its first corner, then of its last

static const float kStep = 6.28318530718f / 4096.0f;   // one of the game's 4096 steps of a circle, in radians

// A wave's or a ring's sine, s (from -1 to 1), bent by the surface's sharpness k: sign(s) times |s| to the power k, so it still runs from -1 to 1
// and keeps its sign. k is held from 0.25 to 4 here as well as by the record's rules, and |s| never below a millionth, so the power never meets a
// 0 or a negative. At k exactly 1 the sine is given back untouched, so a surface with no sharpness set looks exactly as before
float Shaped(float s)
{
    float k = clamp(Height.z, 0.25f, 4.0f);
    return Height.z == 1.0f ? s : sign(s) * pow(max(abs(s), 1.0e-6f), k);
}

// How much of a ring's lift is kept at t, its distance over its radius (0 in its middle, 1 at its rim), for the surface's ring edge e (0 to 1):
// 1 less e times the smooth step 3t^2 - 2t^3, which is 0 in the middle and 1 at the rim, with no slope at either end. At e 0 every ring keeps
// all of its lift, as before
float EdgeKept(float t)
{
    float e = saturate(Height.w);
    float u = saturate(t);
    return 1.0f - e * u * u * (3.0f - 2.0f * u);
}

// A wave's turn at a corner: its turn at the tile's first corner, and its steps for each unit along x and along z
float WaveTurn(float2 here, float4 wave)
{
    return (wave.w + here.x * wave.x + here.y * wave.y) * kStep;
}

// How rough the wind's chop is at a corner, 0.3 to 1: the gusts' two long waves, each from 0 to 1, multiplied, so patches of rough water drift
// downwind between smoother ones (added 2026-12-05 for the AvP port)
float GustAt(float2 here)
{
    float first  = 0.5f + 0.5f * sin(WaveTurn(here, Gusts[0]));
    float second = 0.5f + 0.5f * sin(WaveTurn(here, Gusts[1]));

    return 0.3f + 0.7f * first * second;
}

// THE RINGS' FADE IN (added 2026-12-05 for the AvP port): a ring is born 200 across its radius (particle.cpp AddRippleAt) and comes in as it
// spreads: none of it at 200, half at 1300, all of it from 2400 on, by a smooth step between, the same for its lift and its slope. A young ring
// is only 2 to 4 of the grid's squares across one of its waves (on 100-unit squares), too few corners to draw it, and one thing wading makes
// many: their sum was drawn as a jagged trench along its wake (seen in Colony, 2026-12-05). It goes by the ring's radius in world units, never
// in squares: on stock's 500-unit squares a fade to so many squares would wipe the rings out. The processor fades them the same way
// (avpx_water_card.h RingGrownIn)
static const float kRingBorn  = 200.0f;    // a ring's radius when it is made: none of it shows
static const float kRingGrown = 2400.0f;   // and from here on, all of it

// RingGrownIn: how much of a ring shows, 0 to 1, from its radius in world units (none at kRingBorn, all from kRingGrown).
float RingGrownIn(float radius)
{
    return smoothstep(kRingBorn, kRingGrown, radius);
}

// One ripple's whole lift at a corner: one turn of a wave from its middle to its edge, as high as its amplitude. Its distance is the real one,
// so a ring is a circle (since 2026-12-05; before, the game's quick one, the longer side and half the shorter: an octagon). Whole, as the level
// editor's flat look draws a ring (water.vsh); the game's look takes only as much of it as has come in (RingLift, below)
float RingLiftWhole(float2 here, float4 ripple)
{
    float distance = length(here - ripple.xy);
    float inside = distance < ripple.z ? 1.0f : 0.0f;

    return inside * ripple.w * Shaped(sin(distance / ripple.z * 4090.0f * kStep)) * EdgeKept(distance / ripple.z);
}

// One ripple's lift at a corner in the game's look: as much of it as has come in (RingGrownIn, above; since 2026-12-05)
float RingLift(float2 here, float4 ripple)
{
    return RingLiftWhole(here, ripple) * RingGrownIn(ripple.z);
}

// THE RINGS' CUT (added 2026-12-05 for the AvP port): every ring's lift at a corner is summed apart from the sea's waves, and the sum is held to
// 256 up or down, as stock's EffectOfRipples held it, before the surface's height multiplies the corner's offset (so the cut is 256 times that
// height: stock's own at 100%). Stock kept 100 rings; AvPx keeps up to 8192, and one thing wading makes a ring a frame, about 120 alive at once,
// which summed with no cut stood up as two walls 1.4 to 4.7 m high along its wake (seen in Colony, 2026-12-05). The sea's own waves are never cut:
// a big sea is meant to stand that high. The processor holds the rings the same way (avpx_water_card.h RingsHeld)
static const float kRingsMostLift = 256.0f;

// RingsHeld: the rings' summed lift at a corner, held to kRingsMostLift up or down.
float RingsHeld(float rings)
{
    return clamp(rings, -kRingsMostLift, kRingsMostLift);
}

// Where the rings' sum is held, the cut is flat, so the rings give that corner no slope: the lit water faces the way it is drawn. 1 where it
// isn't held, 0 where it is
float RingsSlopeKept(float rings)
{
    return abs(rings) >= kRingsMostLift ? 0.0f : 1.0f;
}

// ---- THE SLOPES, for the lit water: how fast each of the sums above changes along x and along z, as the grid draws them (and from the real
// circles, not the game's octagon), so the water faces the way it is really drawn.

// How fast Shaped(s) changes with s, AS THE GRID DRAWS IT: its change between the two places the sine can reach across one square of the grid
// (s less d and s plus d, kept from -1 to 1, as a sine never goes past them), over how far apart those are. Not the exact slope, k times |s| to
// the power k - 1: below k 1 that one has no top where the sine crosses 0 (it reached the thousands), and on a surface at sharpness 25% the water
// faced sideways along thin dotted lines, lit from one side and black from the other (seen 2026-12-05), where the triangles drawn lean less than
// 20 degrees. This one is never steeper than Shaped is between two corners of the grid. At k exactly 1 it is 1, the exact slope, so a surface
// with no sharpness set faces exactly as before
float ShapedSlope(float s, float d)
{
    float low  = clamp(s - d, -1.0f, 1.0f);
    float high = clamp(s + d, -1.0f, 1.0f);

    return Height.z == 1.0f ? 1.0f : (Shaped(high) - Shaped(low)) / max(high - low, 1.0e-3f);
}

// How far a sine can move across one square of the grid, where its cosine is c, for a wave whose turn changes by steps (the game's 4096 a circle)
// across one square: the cosine's share of that, and half its square for the top of a crest, where the cosine is 0
float SineMoveAcross(float c, float steps)
{
    float turn = steps * kStep;

    return abs(c) * turn + 0.5f * turn * turn;
}

// How fast EdgeKept(t) changes with t: less e times 6u(1 - u), inside the ring (0 past its rim, where u stops)
float EdgeKeptSlope(float t)
{
    float e = saturate(Height.w);
    float u = saturate(t);
    return (t < 1.0f) ? -e * 6.0f * u * (1.0f - u) : 0.0f;
}

// THE SEA AT A CORNER: its waves (Waves) added up in the list's order, how far they move it sideways (move), and their slope (slope: x along x,
// y along z, for the lit water's facing).
// - With no wind, stock's two, 32 and 16 high, each bent by the surface's sharpness (Shaped), worked out exactly as before the list (the steps of
//   1 and -2, the heights of 32 and 16, and the gusts' 1 change no bit of a float), with no move, and the slope as the grid draws it (ShapedSlope).
// - With wind (added 2026-12-05 for the AvP port), each the plain sine, the chop's made rougher and smoother by the gusts, and each moving the
//   corner along its way toward its crest: a Gerstner crest, where the corners bunch at the crests, which come short and rounded, and spread in
//   the troughs, which come broad. y is down, so a crest is where a wave's sine is -1: there its move, less its move times the cosine, carries
//   the corners on either side toward it. The moves ease to nothing within a few of their own lengths (and at least a square) of the surface's
//   own edges, so the water never pulls away from them. The crest leans the water more and the trough less: its facing's up shrinks at a crest
//   by each move's steepness, so the slope is shared out by what is left of the up (never under 0.3: avpx_water_card.h kMostFold)
float SeaAt(float2 here, out float2 move, out float2 slope)
{
    float offset = 0.0f;
    float upright = 1.0f;
    float gust = GustAt(here);
    bool windy = Wind.x > 0.5f;

    move = float2(0.0f, 0.0f);
    slope = float2(0.0f, 0.0f);

    for (int j = 0; j < WaveCount; j++)
    {
        float s, c;

        sincos(WaveTurn(here, Waves[j]), s, c);

        float rough = WaveWays[j].w > 0.5f ? gust : 1.0f;

        offset += Waves[j].z * rough * (windy ? s : Shaped(s));
        move -= WaveWays[j].xy * (WaveWays[j].z * rough * c);

        // with no wind, its slope as the grid draws it: across a square (Tile.z) its turn moves by its steps along the faster of x and z, a
        // square's worth (stock's first wave a square, its second, x - 2z, twice that). With wind, the plain sine's own
        float bend = windy ? 1.0f : ShapedSlope(s, SineMoveAcross(c, max(abs(Waves[j].x), abs(Waves[j].y)) * Tile.z));

        slope += (Waves[j].z * rough * bend * c * kStep) * Waves[j].xy;
        upright += WaveWays[j].z * rough * length(Waves[j].xy) * kStep * s;
    }

    float2 fromEdge = min(here - SeaSides.xy, SeaSides.zw - here);

    move *= saturate(fromEdge / max(Tile.z, 4.0f * Wind.y)) * Wind.x;
    slope /= upright;
    return offset;
}

// The sea's waves at a corner, and how far they move it sideways (SeaAt)
float SwellOffsetAndMove(float2 here, out float2 move)
{
    float2 slope;

    return SeaAt(here, move, slope);
}

// The sea's waves at a corner (SeaAt)
float SwellOffset(float2 here)
{
    float2 move, slope;

    return SeaAt(here, move, slope);
}

// Their slope: x along x, y along z (SeaAt)
float2 SwellSlope(float2 here)
{
    float2 move, slope;

    SeaAt(here, move, slope);
    return slope;
}

// THE CALM (added 2026-12-05 for the AvP port): how much of the wind's waves a corner keeps, from its calm in the per-corner stream (stream 1's w, 0
// under a roof to 255 open to the sky, made as the level starts: avpx_water_edges.h (b), avpx_water_stream.h). Only with wind: stock's two waves,
// with no wind, never fade. Only the waves' heights and slopes fade, never their sideways moves: the calm changes over a cell or two, and moves faded
// that fast would carry a corner just outside a roof past its neighbour just inside, folding the water over itself. So under a roof the water lies
// flat while its corners still slide with the swell; its picture stays still (PicturePlace, below). The processor fades the same way
// (avpx_water_card.h SeaCornerAt). Known: at a big sea the water drops from the open sea's height to flat across those cells, a ramp at a doorway
float WindCalm(float4 edge)
{
    return Wind.x > 0.5f ? saturate(edge.w / 255.0f) : 1.0f;
}

// WHERE A CORNER'S PICTURE IS TAKEN FROM (added 2026-12-05 for the AvP port): on the open sea (calm 1), its still place, so the picture rides with
// the corner as the crests carry it, as a wave carries what floats on it; under a roof (calm 0), where the corner is drawn, so the flat water's
// picture stays still while its corners slide under it; between, a share of each. Where the calm changes over a cell or two at a big sea, the
// picture is squeezed and stretched in that band (the doorway's ramp)
float2 PicturePlace(float2 here, float2 move, float calm)
{
    return here + move * (1.0f - calm);
}

// RingLift's slope: x along x, y along z. Out from the ring's middle, by how fast its lift changes with distance; nothing at its very middle
// (where no way is out) or past its rim. As much of it as of its lift has come in (RingGrownIn: the radius is the same all over the ring)
float2 RingSlope(float2 here, float4 ripple)
{
    float2 away = here - ripple.xy;
    float distance = length(away);
    float inside = (distance < ripple.z && distance > 0.001f) ? 1.0f : 0.0f;
    float radius = max(ripple.z, 0.001f);
    float t = distance / radius;
    float s, c;

    sincos(t * 4090.0f * kStep, s, c);

    // across a square its turn moves by the square's share of the radius, of its 4090 steps
    float across = SineMoveAcross(c, Tile.z / radius * 4090.0f);
    float change = ripple.w * (ShapedSlope(s, across) * c * 4090.0f * kStep * EdgeKept(t) + Shaped(s) * EdgeKeptSlope(t)) / radius;

    return inside * change * RingGrownIn(ripple.z) * away / max(distance, 0.001f);
}

// ---- WHERE A CORNER GOES and how it looks, the same for both

// Where the corner stands, in the space the light list's shaders use (y turned upside down from the game's view: lightShapes.fxh)
float4 WaterOnList(float2 here, float height)
{
    float4 world = float4(Tile.x + here.x, Tile.w + height, Tile.y + here.y, 1.0f);
    float3 view  = float3(dot(world, WorldToView[0]), dot(world, WorldToView[1]), dot(world, WorldToView[2]));

    return float4(view.x, -view.y, view.z, 1.0f);
}

// ...and on the screen
float4 WaterProjected(float4 onList)
{
    return float4(dot(onList, ProjectionDown[0]), dot(onList, ProjectionDown[1]), dot(onList, ProjectionDown[2]), dot(onList, ProjectionDown[3]));
}

// Stock's see-through: 128 less a quarter of how far the corner moved, of 255, counting at most stock's 256 of it, so a corner past that is
// as see-through as stock's highest and lowest, never wholly clear or wholly solid
float WaterSeeThrough(float offset)
{
    return (128.0f - trunc(clamp(offset, -256.0f, 256.0f) / 4.0f)) / 255.0f;
}

// Stock's picture: a quarter of the distance, nudged 128 by a wave of the corner's own height, times the scale, and a 256th
float2 WaterPicture(float2 here, float offset)
{
    float lifted = Colour.w + 16.0f * offset;

    return float2(((Picture.x + here.x) / 4.0f + 128.0f * sin(lifted * kStep)) * Picture.z + 1.0f / 256.0f,
                  ((Picture.y + here.y) / 4.0f + 128.0f * sin((lifted + 200.0f) * kStep)) * Picture.w + 1.0f / 256.0f);
}
