// floodSnowCurtain.vsh: THE DUSTY STREAM AS A CURTAIN, one corner of it. Written 2026-12-22 for the AvP port (the rain and snow proof of concept).
//
// Asked for in these words, relayed: "Curtain shader" (the stream was "barely viewable with the storm" as small falling squares), then "Veis with 2 faces in a wedge shape instead
// of 1 flush with the geometry". Over each lip that streams hangs ONE VEIL of dust, as thick as the snow the card sheds over that lip (snowStream.fxh: the
// flow and the landing on the snow's drawn top are the stream's own):
//   - where a wall stands under the lip, the veil runs DOWN THE WALL'S FACE, a little off it, to the ground at its foot;
//   - off an overhang, and where no wall is, it hangs FREE on the fall's own path (out by the drift, down as the time squared).
// The game works each corner's place out once a level, against the bare ground (flood_snow_draw.cpp MakeCurtains, THE FALL'S SHAPE); here only the snow at
// the foot is read: the veil's last piece shortens as the snow's top rises under it, each corner by its own share (Foot.z).
// The lips along an edge are linked end to end into RIBBONS: a short BRIDGE fills the gap between two linked ends, so an edge's veil is one sheet.
// A piece never turns with the eye; it fades as it turns edge-on, where it would be a line. Its look (the grains, the sway, the thinning) is worked out per
// pixel (floodSnowCurtain.psh). With no flow over the lip, or no room left to fall, it is drawn nowhere.
// Without it the snow a roof sheds would vanish at the lip. READ FIRST: snowStream.fxh (the flow and the landing), then vs_main.
// FOR WATER THIS IS THE OLDER WAY: the one water surface hangs its own falls from the mesh's brinks (game/weather-water/water_faces.h, drawn by
// waterSurface.vsh and waterSurface.psh), and at this head the curtain still draws for water beside them. For snow it is the only stream.

#include "snowStream.fxh"   // the flow and the landing

struct VS_INPUT
{
    float4 Start : POSITION0;   // x, y, z: this corner's own place against the bare ground (world mm, y down); w: its place along its chain of lips, mm (the grains run on it)
    float4 Fall  : TEXCOORD0;   // x, y: its column's FOOT (world x and z, mm), where the landing's snow is read; z: the y of the bare ground there; w: the fall's time, seconds
    float4 Cells : TEXCOORD1;   // x, y: the lip's high cell's place in the card's pictures (its flow), 0 to 1 each; z, w: the way the piece runs along, flat
                                // (unit, x and z): a sheet's, its lip's edge or its wall's top edge; a bridge's, from one linked end to the other
    float4 Foot  : TEXCOORD2;   // x: the foot's distance to the cut's outline (mm); y: its hold (0 to 1); z: how much of the snow's lift at the foot this corner
                                // takes (0 at the top to 1 at the foot); w: how far through the fall's time it is (0 at the lip, 1 at the foot)
    float4 Look  : TEXCOORD3;   // x: how far down the path from its top this corner is, against the bare ground (mm); y: soft here (0 at a free end, 1 inside);
                                // z: the y of its column's top; w: 0 (unused)
    float4 More  : TEXCOORD4;   // x: its chain's whole length, mm; y: 1 on a BRIDGE between two linked lips, else 0; z: 1 where it lies on a wall's face; w: 0
};

struct VS_OUTPUT
{
    float4 Position : POSITION;
    float4 Tex0     : TEXCOORD0;   // x: its place along its chain (mm); y: how far through the fall's time; z: the flow's share; w: soft here
    float4 Tex1     : TEXCOORD1;   // x: its chain's whole length (mm); y: the fall's time (s; water's streaks run by it); z: how much is shown by its distance, its turn to the eye and its fall; w: its depth from the eye (mm)
    float4 Tex2     : TEXCOORD2;   // x, y: its world x and z (the level's light is read there); z: how far down the path it is now (mm); w: 1 on a wall's face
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
sampler2D Cells          : register(s2);    // its third: the cells' picture the card was sent (AvPxSnowCard_Cells): a, each cell's ground y
float4 GroundRead        : register(c17);   // x: 1 when Cells is there and the map's size (the depth is then read on the foot's own ground); z: the map's cell, mm
float4 MapPlace          : register(c15);   // where the map lies: its low corner's world x and z, and one over its size along each (mm)
float4 MapSize           : register(c16);   // the card's pictures' texels across and along (the map's cells), and one over each
float4 CardRows          : register(c19);   // THE TALL PICTURE (water_tall.h; snowPools.fxh CardUvOf): Shed, DepthRead and Cells hold every sheet, one under the other: x the map's cells along z; y this draw's sheet's first row; z 1 over the rows; w the rows
float4 Material          : register(c18);   // the card's material, as the ground's vertex shader takes it (floodSnowGround.vsh c18): x: 1 for WATER; y: the film's cap, mm; z: the pool's depth scale, mm

VS_OUTPUT vs_main(in VS_INPUT In)
{
    VS_OUTPUT Out;

    float whole = StreamWhole(Shed, In.Cells.xy, Curtain.x, CardRows);

    // WHERE IT LANDS: the drawn top at its column's foot (the ground's own lift there: the snow's, or the water's film or pool), and so how far that top stands
    // over the bare ground the game placed this corner against. The corner comes up by its share of that
    float landY = StreamLandY(DepthRead, Cells, GroundRead, In.Fall.xy, MapPlace, MapSize, In.Fall.z, StreamMore.x, In.Foot.x, In.Foot.y, Pools.x, Material, CardRows);
    float raised = max(In.Fall.z - landY, 0.0f);
    float3 place = float3(In.Start.x, In.Start.y - raised * saturate(In.Foot.z), In.Start.z);

    // NO ROOM TO FALL, NO CURTAIN (asked of the first look in these words, relayed: "some are triangles"): as the snow builds under a lip its top rises toward
    // the lip, and the fall shortens to nothing. A curtain with no fall left would lie flat over the snow, or, where one column still falls and the next
    // doesn't, hang as a hard triangle. So each column shows only as much as it falls: whole from the hard angle's own drop, none at a third of it
    float drop = StreamDrop(In.Look.z, landY);
    float falls = smoothstep(Curtain.w / 3.0f, Curtain.w, drop);
    // (how far down the path it is now: the path against the bare ground, shortened as the fall is)
    float down = In.Look.x * saturate(drop / max(In.Fall.z - In.Look.z, 1.0f));

    // HOW MUCH IS SHOWN by its distance (fading out over the last quarter to the farthest) and by its turn to the eye: a piece faces square to the way it
    // runs (a sheet, its lip's or its wall's edge; a bridge, from one linked end to the other: between two staggered ends that runs across the edge, and
    // judged by the sheets' way out a bridge was drawn edge-on, its grains on one curve, a dotted arc in the air). It fades as it turns edge-on
    float3 fromEye = place - Camera.xyz;
    float away = length(fromEye);
    float3 toward = fromEye / max(away, 1.0f);
    float turned = smoothstep(0.15f, 0.5f, abs(dot(toward, float3(-In.Cells.w, 0.0f, In.Cells.z))));
    float shown = (1.0f - smoothstep(0.75f * StreamMore.y, StreamMore.y, away)) * turned * falls;

    float4 world = float4(place, 1.0f);
    float viewDepth = dot(world, WorldToView[2]);

    // no flow over the lip: drawn nowhere (before the near plane); every corner of a lip reads the same flow, so a curtain is whole or gone. A bridge's two
    // columns read two lips' flows, so it is never put away (a dry side's alpha is 0 by its flow, below)
    Out.Position = whole < 0.0001f && In.More.y < 0.5f ? float4(0.0f, 0.0f, -1.0f, 1.0f) : StreamOnScreen(place, WorldToView, ProjectionDown);
    Out.Tex0 = float4(In.Start.w, saturate(In.Foot.w), whole, saturate(In.Look.y));
    Out.Tex1 = float4(In.More.x, max(In.Fall.w, 0.05f), shown, viewDepth);
    Out.Tex2 = float4(place.xz, down, saturate(In.More.z));
    return Out;
}
