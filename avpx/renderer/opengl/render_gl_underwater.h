// render_gl_underwater.h: the look under AvPx's water, drawn with OpenGL. Written 2026-12-15 for the AvP port.
//
// WHAT IS SHARED AND WHAT IS NOT. underwater_view.cpp works out WHEN the look is drawn and WHAT it holds: where the eye is, how far under the water each of 34
// places on the nearest slice of the view is (the water's line), how those ease, which water it is, and what colour the water has. All of that is plain C++, the
// same for every renderer. The last step is the card's: copy the finished frame, halve the copy down to a few pixels for the place's tone, and draw the screen
// back as 16 narrow strips through a pixel shader. Direct3D 9's version of that last step is in underwater_view.cpp itself (under USE_D3D9); this is OpenGL's,
// the same steps in the same order, and it is given the same numbers.
//
// THE SCENE STAYS IN THE WINDOW'S OWN FRAMEBUFFER (render_gl_targets.h). The copy, the halves and the eased tone are pictures the card draws into: made once for
// the screen's size, and made again when that changes or when the renderer lets all its targets go.
//
// THE MURK'S DISTANCE. Direct3D reads each pixel's own distance from the frame's distance picture when it has one (the surface pictures make it: render_gl_surface_pictures.h hands
// it as a handle, the same pointer the game passes Direct3D's draw). OpenGL does the same with that picture's texture; a frame that has none is taken as the same even distance
// away over the view, as Direct3D's is (kEvenDistance in underwater_view.cpp).

#ifndef RENDER_GL_UNDERWATER_H
#define RENDER_GL_UNDERWATER_H

#include "renderer.h"   // texID_t

// The look under the water on OpenGL: the finished frame is copied, the copy is halved to the place's tone, and the screen is drawn back in narrow strips through a pixel shader
namespace UnderwaterGL
{
	// How many strips the screen is drawn in, and so how many places along the slice's top and bottom edge are asked about (one more than strips each)
	int const kColumns = 16;
	// How many places along the slice's top and bottom edge are asked about: one more than the strips, for each of the two edges
	int const kSamples = 2 * (kColumns + 1);

	// Whether OpenGL can be drawn with now (a window and its functions). With no screen at all (the program with no window) this is false and nothing here is called again.
	bool Ready();

	// Whether the look's two programs are made: tried the first time it is asked, once more each time until they are, and the log says why they aren't
	bool LookMade();

	// The finished frame copied into a picture of its own, and that picture's size. The copy, the halves and the eased tone are made on the first call, and again for a new
	// screen size. False (nothing drawn then) when the card can't.
	bool CopyFrame(int *width, int *height);

	// The copy halved down to a few pixels each way, and the smallest eased into the place's tone over seconds (copied in full the first time). False when it can't: the
	// water then takes its colour from the tint alone.
	bool MakePlaceTone(double seconds);

	// The average colour of a picture of the game's, 0 to 1 for red, green and blue, read from its smallest copy. False when it can't be read (not a 32 bits a pixel
	// picture); rgb is left as it was.
	bool PictureAverage(texID_t picture, float rgb[3]);

	// The numbers of one frame's look: what Direct3D's constants c1, c2, c3 and c5 and c6 hold (avpx/shaders/hlsl/underwaterTone.psh says what each is)
	struct Look
	{
		float shown[kSamples];     // how far under the water each place is, as eased: the top edge left to right, then the bottom edge
		float look[4];             // c1: how soft the line is, how much of the look shows, how far the wobble moves, the wobble's turns
		float tint[4];             // c2: the water's fixed colour, and how far one sees
		float toneMix[4];          // c5: what counts of the place and the water's picture, the tint's share, how much the far things fade
		float pictureTone[4];      // c6: the water's picture's average colour, and its light
		float worldEdge[4];        // c3 for the world's pixels: their distance (below 0: read it from the depth picture), the line's brightness and width, the wobbles
		float gunEdge[4];          // c3 for the gun's pixels
		const void *depthPicture;  // the frame's distance picture as the handle render_gl_targets.h gives (GLTarget_PictureHandle), or 0 when the frame has none
		bool placeMade;            // the place's tone was made this frame (MakePlaceTone)
		bool gunDrawn;             // the gun was drawn over a cleared depth buffer, so its pixels can be told from the world's
	};

	// Whether this handle is a picture the card can read (so a frame's distance picture is used, or the even murk is). 0 is not.
	bool DepthUsable(const void *depthPicture);

	// Draws the look over the frame that CopyFrame copied: the world's pixels, then the gun's when the gun was drawn
	void Draw(const Look &look);

	// The look is starting again (the eye was out of the water and is in it): the place's tone starts from where the eye is now, not from where it last was
	void LookStartsAgain();

	// Gives back the pictures made here (the renderer's targets are let go together; this forgets them so they are made again)
	void LetGo();
}

#endif
