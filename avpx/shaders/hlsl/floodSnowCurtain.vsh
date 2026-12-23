// floodSnowCurtain.vsh: THE DUSTY STREAM AS A CURTAIN, one corner of it. Written 2026-12-22 for the AvP port (the rain and snow proof of concept).
//
// Asked for in these words, relayed: "Curtain shader" (the stream "barely viewable with the storm" as specks). Over each lip that streams, a curtain of dust
// hangs down the fall the specks take (snowStream.fxh: the same flow, the same path, the same landing on the snow's drawn top): ONE SHEET in the edge's own
// plane, along the edge from end to end and down the fall in rows, that never turns with the eye, so two lips side by side along one edge meet with no seam.
// The lips along an edge are linked end to end into RIBBONS (flood_snow_draw.cpp MakeCurtains): a short BRIDGE fills the gap between two linked ends, and at
// a link the sheets and the bridge take one way out, so a stepped or staggered edge falls and shades as one sheet.
// It fades as it turns edge-on to the eye, where it would be a line. Its look (the grains, the sway, the thinning) is worked out per pixel (floodSnowCurtain.psh). With no flow over the lip, the curtain is drawn nowhere.

#include "snowStream.fxh"   // the flow, the landing and the fall

struct VS_INPUT
{
    float4 Start : POSITION0;   // x, y, z: this column's place on the lip's edge (world mm, y down); w: the place along its chain of lips, mm (the grains run on it)
    float4 Fall  : TEXCOORD0;   // as a speck's: x, y how far it drifts out over the drop (mm, x and z); z: the y of the ground at the foot; w: the fall's time, seconds
    float4 Cells : TEXCOORD1;   // x, y: the lip's high cell's place in the card's pictures (its flow), 0 to 1 each; z, w: the way the piece runs along, flat
                                // (unit, x and z): a sheet's, its lip's edge; a bridge's, from one linked end to the other
    float4 Foot  : TEXCOORD2;   // x: the foot's distance to the cut's outline (mm); y: its hold (0 to 1); z: 0 (unused); w: the row,
                                // how far down the fall (t: 0 at the lip, 1 at the foot)
    float4 Look  : TEXCOORD3;   // x: 0 (unused); y: soft here (0 at a free end, 1 inside); z: 0 (unused); w: 1 on a BRIDGE between two linked lips
                                // (flood_snow_draw.cpp MakeCurtains), else 0
};

struct VS_OUTPUT
{
    float4 Position : POSITION;
    float4 Tex0     : TEXCOORD0;   // x: the place across the dust (mm); y: t; z: the flow's share; w: soft here
    float4 Tex1     : TEXCOORD1;   // x: 0 (unused); y: the fall's time (s; water's streaks run by it); z: how much is shown by its distance and its turn to the eye; w: its depth from the eye (mm)
    float4 Tex2     : TEXCOORD2;   // x, y: its world x and z (the level's light is read there); z: the fall's whole drop here (mm); w: 0
};

float4 WorldToView[3]    : register(c0);    // the game's ViewMatrix, a line for each of x, y and z
float4 ProjectionDown[4] : register(c3);    // the game's projection, read down its columns
float4 Camera            : register(c7);    // the eye's x, y and z in the world; w: the time, in seconds
float4 Pools             : register(c12);   // x: the widest a piece of the cut is, mm (floodSnowGround.vsh's gate: the same)
float4 Curtain           : register(c13);   // x: the flow (mm a second) at which a lip's stream is whole; y, z: 0 (unused);
                                            // w: the fall at which a curtain is whole (mm: the hard angle's own drop, kAvPxEdgeDropsFrom); a third of it or less, none
float4 StreamMore        : register(c14);   // x: how far the ground's corners lie over their floor (kLiftOffFloor, mm); y: the farthest it is drawn (mm)
sampler2D Shed           : register(s0);    // the vertex shader's first sampler: the card's flow over each lip (AvPxSnowCard_Shed), mm a second
sampler2D DepthRead      : register(s1);    // its second: the card's snow depth, mm (AvPxSnowCard_Read)
sampler2D Cells          : register(s2);    // its third: the cells' picture the card was sent (AvPxSnowCard_Cells): a, each cell's ground y (as the specks')
float4 GroundRead        : register(c17);   // x: 1 when Cells is there and the map's size (the depth is then read on the foot's own ground); z: the map's cell, mm
float4 MapPlace          : register(c15);   // where the map lies: its low corner's world x and z, and one over its size along each (mm)
float4 MapSize           : register(c16);   // the card's pictures' texels across and along (the map's cells), and one over each

VS_OUTPUT vs_main(in VS_INPUT In)
{
    VS_OUTPUT Out;

    float t = saturate(In.Foot.w);
    float whole = StreamWhole(Shed, In.Cells.xy, Curtain.x);

    // WHERE IT LANDS AND THE FALL: this column's own foot, as a speck from here would land
    float2 foot = In.Start.xz + In.Fall.xy;
    float landY = StreamLandY(DepthRead, Cells, GroundRead, foot, MapPlace, MapSize, In.Fall.z, StreamMore.x, In.Foot.x, In.Foot.y, Pools.x);
    float3 place = StreamFallPlace(In.Start.xyz, In.Fall.xy, landY, t);
    // NO ROOM TO FALL, NO CURTAIN (asked of the first look in these words, relayed: "some are triangles"): as the snow builds under a lip its top rises toward
    // the lip, and the fall shortens to nothing. A curtain with no fall left would lie flat over the snow, or, where one column still falls and the next
    // doesn't, hang as a hard triangle. So each column shows only as much as it falls: whole from the hard angle's own drop, none at a third of it
    float drop = StreamDrop(In.Start.y, landY);
    float falls = smoothstep(Curtain.w / 3.0f, Curtain.w, drop);

    // HOW MUCH IS SHOWN by its distance (fading out over the last quarter to the farthest) and by its turn to the eye: a piece faces square to the way it
    // runs (a sheet, its lip's edge; a bridge, from one linked end to the other: between two staggered ends that runs across the edge, and judged by the
    // sheets' way out a bridge was drawn edge-on, its grains on one curve, a dotted arc in the air). It fades as it turns edge-on, where it would be a line
    float3 fromEye = place - Camera.xyz;
    float away = length(fromEye);
    float3 toward = fromEye / max(away, 1.0f);
    float turned = smoothstep(0.15f, 0.5f, abs(dot(toward, float3(-In.Cells.w, 0.0f, In.Cells.z))));
    float shown = (1.0f - smoothstep(0.75f * StreamMore.y, StreamMore.y, away)) * turned * falls;

    float4 world = float4(place, 1.0f);
    float viewDepth = dot(world, WorldToView[2]);

    // no flow over the lip: drawn nowhere (before the near plane); every corner of a lip reads the same flow, so a curtain is whole or gone. A bridge's two
    // columns read two lips' flows, so it is never put away (a dry side's alpha is 0 by its flow, below)
    Out.Position = whole < 0.0001f && In.Look.w < 0.5f ? float4(0.0f, 0.0f, -1.0f, 1.0f) : StreamOnScreen(place, WorldToView, ProjectionDown);
    Out.Tex0 = float4(In.Start.w, t, whole, saturate(In.Look.y));
    Out.Tex1 = float4(0.0f, max(In.Fall.w, 0.05f), shown, viewDepth);
    Out.Tex2 = float4(place.xz, drop, 0.0f);
    return Out;
}
