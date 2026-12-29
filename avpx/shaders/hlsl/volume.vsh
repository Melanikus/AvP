// volume.vsh: puts a kept shadow prism on the screen. Without it the kept shadow volumes could not be drawn (they would have to be rebuilt each frame). Its corners stay on the card in the world's numbers, so all that changes from frame to frame is this one
// matrix, which takes a place in the world straight to the screen. See avpx/renderer/shared/shadow_volumes.cpp. A prism only marks the stencil, so it has no colour.
float4x4 WorldToClip;

// vs_main: Puts a kept shadow prism on the screen with one matrix (the prism's corners stay on the card in world numbers); no colour, only the stencil is marked.
float4 vs_main(float4 Position : POSITION) : POSITION
{
    return mul(Position, WorldToClip);
}
