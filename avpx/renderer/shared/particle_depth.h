// How far out a particle "drawn at the back" is moved, so that everything the level draws is in front of it (#176).
// Written 2026-11-09 by Melanikus for the AvP port. Reported by Bobblen147.
//
// THE 1999 GAME: particle.cpp's table marks some particles "drawn at the back" (IsDrawnAtBack). The only one is the star, PARTICLE_STAR:
// the starry night sky on levels like Stranded and Orbital. The 1999 Direct3D code gave such a particle's corners the depth at the very
// back of the view, whatever their real distance, so every wall and cliff the level drew was in front of it. The stars need that: they sit
// on a ball only about 65 metres round the camera (CreateStarArray in kshape.cpp), so at their own distance a cliff further away than that
// is behind them.
//
// WHAT WENT WRONG: when the game was moved to the graphics card's own transform (the hardware T&L port), a particle's corners became points
// in front of the camera, and the card works their depth out from how far away they are. The drawing code still worked out the "at the
// back" depth, but never used it. So the stars were drawn at their real 65 metres, in front of every cliff further away than that: #176.
//
// THE CURE: each corner is moved out along its own line from the eye. A point twice as far away and twice as far to the side lands on the
// same pixel, so the star covers exactly the pixels it did, in the same colour (the particles' drawing reads nothing from their depth).
// Only its depth changes: now everything the level draws nearer than where it's moved to is in front of it.
//
// HOW FAR: 90% of the farthest the camera draws (zFar in d3d_render.cpp, 8 km), so 7.2 km. Not all the way: a corner near the farthest can be
// cut off by rounding, and the star would flicker. Its depth, worked out in floats, has to stay clear of the far edge by more than rounding can
// carry it: at 8 km, 99% would leave it only 1 rounding step clear, and 90% leaves it 7 (tests/draw_order_test.cpp). With the 24-bit depth
// picture the game asks for first (D3DFMT_D24S8), scenery up to 4 km away is in front of a star by over 100 of the depth picture's steps.
// (Until 2026-12-21 the farthest was 1 km and this 99%, 990 metres.)
//
// A corner nearer than the camera's nearest (zNear), behind the camera, or not a number at all is left where it is, so the card cuts it off
// as it always has.

#ifndef PARTICLE_DEPTH_H
#define PARTICLE_DEPTH_H

// How much of the farthest distance the camera draws a particle at the back is moved out to
const float kParticleAtTheBackShare = 0.9f;

// What to multiply a corner's three numbers by, to move it out to the back. distance is how far in front of the camera the corner is,
// nearest and farthest are the camera's nearest and farthest. Gives back 1, which moves nothing, for a corner the card won't draw anyway.
inline float ParticleDepth_AtTheBack(float distance, float nearest, float farthest)
{
	// written this way round so a distance that isn't a number (NaN) also lands here: every comparison with one is false
	if (!(distance >= nearest))
	{
		return 1.0f;
	}

	return (farthest * kParticleAtTheBackShare) / distance;
}

#endif
