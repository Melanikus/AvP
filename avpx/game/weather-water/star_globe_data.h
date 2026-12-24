// star_globe_data.h: the numbers of the star globe, the same for every renderer.
//
// WHAT IT IS FOR. The globe of stars and gas clouds round a star system (star_globe.h; shaders/starGlobe.psh says how its stars and clouds are made) is
// drawn by Direct3D 9 (star_globe.cpp) and by OpenGL (render_gl_star_globe.cpp). What is not the card's is here once, so the two cannot drift apart: the
// colours of the star kinds, the noise the clouds are made from, where in it a system's clouds are, and the globe's own faces, turned into the eye's view,
// with the numbers the pixel shader is given. Nothing here reads anything but what it is given. READ FIRST: Make.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include <vector>

// Everything about the globe's numbers is in this namespace. No game state; nothing is drawn.
namespace StarGlobeData
{
	// kKindsAcross: texels. The star kinds' colours: the Kinds picture's texels, each kind in as many as how often it comes (starGlobe.psh kKindsAcross)
	int const kKindsAcross = 16;

	// The noise volume's size each way (kNoiseTexels, texels) and its bytes (kNoiseBytes): one a texel, the texel at (x, y, z) at (z * kNoiseTexels + y) * kNoiseTexels + x
	int const kNoiseTexels = 32;
	size_t const kNoiseBytes = (size_t)kNoiseTexels * (size_t)kNoiseTexels * (size_t)kNoiseTexels;

	// The red, green and blue, 0 to 255, of each of the Kinds picture's texels
	void KindsColours(uint8_t out[kKindsAcross][3]);

	// The noise volume's bytes, from a fixed seed and the texels' own places: the same on every run and every card. out holds kNoiseBytes
	void NoiseBytes(uint8_t *out);

	// Where in the noise a system's clouds are, in texels, from the system's number's bits: three numbers, each 0 to under kNoiseTexels
	void CloudsAt(unsigned int seed, float out[3]);

	// One drawing's numbers: what a renderer needs for one frame of the globe. Made by Make.
	struct Drawing
	{
		std::vector<float> corners;   // the globe's triangles, three corners each, x, y and z of each in the eye's view
		float globe[4];               // .x the system's number 0 to 1, .y cells from the ball's middle to its edge, .z the share of cells with a star, .w one pixel's width on the sky, in radians
		float toWorld[3][4];          // the eye's view turned back into the world's ways, a row each
		float clouds[4];              // .xyz where in the noise the clouds are, .w how bright
		int turn;                     // how the first face wholly in front of the eye turns on the screen: 1 clockwise, -1 counterclockwise, 0 not known (Direct3D 9 culls by it; OpenGL's renderer culls none)
	};

	// The drawing for a view: the game's view (kshape.cpp ViewMatrix, twelve numbers) and projection (its _11, _22, _33 and _43), the viewport's height in pixels, and the system's number.
	// False when the view or the projection can't give a globe (a view that squashes a way to nothing, a projection with no nearest and farthest, no height)
	bool Make(unsigned int seed, float const view[12], float p11, float p22, float p33, float p43, unsigned int viewportHeight, Drawing *out);
}
