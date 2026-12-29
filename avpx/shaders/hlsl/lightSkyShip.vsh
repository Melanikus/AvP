// lightSkyShip.vsh: A SHIP IN THE SKY (avpx/game/weather-water/ship_record.h; avpx/game/weather-water/sun_light.cpp, DrawTheShips), the vertex half (the pixel half is
// lightSkyShip.psh). Without it the ship's model would not be placed on the sky. READ FIRST: the register list below.
//
// A ship is a real model, its triangles sent to the card once for a level and drawn as a shape in the sky each frame, the way a far-off
// ship would be seen. This moves each of its corners from the model's own space to the screen. Its corners are the model's points as the
// record holds them (whole steps), so all the sizes and turns are in the numbers below, worked out once a frame for the ship
// (sun_light.cpp, ShipNumbersFor):
//   c0: the ship's own view of depth: .x and .y how wide the view is across and up (the game's own, so the ship sits on the sky where the
//       sky is), .z and .w turn a distance into the depth the card compares (a near and a far edge just round the ship, so its own parts
//       hide each other finely)
//   c1 to c3: from the model to the camera's space, one line for each of across, up and ahead: the model's three axes in the camera's
//       space, times the size of a step, and the ship's middle in .w
//   c4 to c6: the same turn without the size, for the faces' outward ways
// Written 2026-12-14 for the AvP port.

// What the game gives for each corner this vertex shader draws.
struct VS_INPUT
{
    float3 Position : POSITION;
    float3 Normal   : NORMAL;
    float2 Texture  : TEXCOORD0;
};

// What goes on from this vertex shader to the pixel shader.
struct VS_OUTPUT
{
    float4 Position : POSITION;
    float2 Texture  : TEXCOORD0;
    float3 Normal   : TEXCOORD1;    // the face's outward way, in the camera's space
    float3 Look     : TEXCOORD2;    // where this point is, in the camera's space (the way the eye looks to reach it)
};

// Card: c0, the ship's own view of depth: how wide the view is across and up, and the two numbers that turn a distance into the depth the card compares.
float4 Card       : register(c0);
// ToCamera: c1 to c3, from the model to the camera's space, one line each for across, up and ahead: the model's axes times the size of a step, and the ship's middle in .w.
float4 ToCamera[3]: register(c1);
// Turn: c4 to c6, the same turn without the size, for the faces' outward ways.
float4 Turn[3]    : register(c4);

// vs_main: Places a ship's model on the sky: moves each corner from the model's own space to the camera's and to the screen, with the ship's own near and far depth so its parts hide each other.
VS_OUTPUT vs_main(in VS_INPUT In)
{
    VS_OUTPUT Out;
    float4 place = float4(In.Position, 1.0f);
    float3 look  = float3(dot(place, ToCamera[0]), dot(place, ToCamera[1]), dot(place, ToCamera[2]));

    // the game's own perspective (d3d_render.cpp UpdateProjectionMatrix), with the ship's own near and far edges for its depth
    Out.Position = float4(look.x * Card.x, look.y * Card.y, look.z * Card.z + Card.w, look.z);
    Out.Texture  = In.Texture;
    Out.Normal   = float3(dot(In.Normal, Turn[0].xyz), dot(In.Normal, Turn[1].xyz), dot(In.Normal, Turn[2].xyz));
    Out.Look     = look;

    return Out;
}
