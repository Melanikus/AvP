// render_gl_targets.h: pictures the OpenGL renderer draws INTO, and back to the screen (written 2026-12-15 for the AvP port).
//
// WHY. The game's lights, shadows, water and the like draw into pictures and read them back as pictures: Direct3D's device->SetRenderTarget, CreateTexture(D3DUSAGE_RENDERTARGET),
// StretchRect (avpx/renderer/direct3d9/surface_pictures.cpp, pixel_lights.cpp, d3d_render.cpp's shadow pass, underwater_view.cpp, sun_light.cpp). OpenGL does it with framebuffer objects, and this file is
// the whole of that for the OpenGL renderer, so the passes that need it call these and no OpenGL of their own for pictures.
//
// THE SCREEN STAYS THE WINDOW. The scene is drawn into the window's own framebuffer, as it always was, and "the screen" here (target 0) is that framebuffer. A picture can't borrow the
// window's depth and stencil, which Direct3D lets every target share, so the world's depth and stencil are COPIED into a picture's own depth when a pass asks (GLTarget_CopyWorldDepth),
// at the moment it asks, which is the moment Direct3D would have used them. Going back to the screen leaves its depth and stencil as the scene left them.
//
// THE WAY UP. A picture is stored the way OpenGL draws: its first row is the BOTTOM of what was drawn, so the fragment at gl_FragCoord (x, y) is at texel (x / width, y / height) with
// y up. Nothing here flips it. (Direct3D's v goes down: a shader that reads a picture with Direct3D's v reads it at 1 - v.)
//
// THE SIZE OF A DRAW. Binding a target sets the viewport to the target's whole size (as Direct3D's SetRenderTarget does) and says that size to RenderGL_SetHalfPixelFor
// (render_gl_surface.h: the half pixel Direct3D's shaders are built around is that surface's), and says the screen's size again when the screen is bound again.
//
// A TARGET HAS UP TO 4 COLOUR PICTURES (a shader writes them at once, to outputs 0 to 3) AND AN OWN DEPTH, OR NONE. Every call takes the OpenGL context to be current on this thread (the
// game's one thread), and says why in the log when it can't do what was asked. Nothing here is thread safe.

#ifndef RENDER_GL_TARGETS_H
#define RENDER_GL_TARGETS_H

#include <stdint.h>

// The target's number. 0 is always the SCREEN (the window's own framebuffer); a made one is 1 or more; a failed one is also 0 and is told apart by the call that gave it (GLTarget_Create
// says in the log why).
typedef int GLTargetId;

// What a colour picture holds, by the Direct3D format it stands in for (and what OpenGL calls it)
enum GLTargetColour
{
	kGLTargetNone,      // no picture at this output
	kGLTargetRGBA8,     // D3DFMT_A8R8G8B8: 8 bits each of red, green, blue and alpha (GL_RGBA8)
	kGLTargetRGB10A2,   // D3DFMT_A2R10G10B10: 10 bits each of red, green and blue, 2 of alpha (GL_RGB10_A2)
	kGLTargetR32F,      // D3DFMT_R32F: one 32-bit float (GL_R32F)
	kGLTargetRG16F,     // D3DFMT_G16R16F: two 16-bit floats (GL_RG16F)
	kGLTargetR16F,      // D3DFMT_R16F: one 16-bit float (GL_R16F)
	kGLTargetRGBA16F    // D3DFMT_A16B16G16R16F: four 16-bit floats (GL_RGBA16F)
};

// A target's own depth
enum GLTargetDepth
{
	kGLTargetNoDepth,   // none: the draw has no depth test
	kGLTargetD24S8,     // D3DFMT_D24S8: 24 bits of depth and 8 of stencil (GL_DEPTH24_STENCIL8): the one the world's depth and stencil are copied into
	kGLTargetD24X8      // D3DFMT_D24X8: 24 bits of depth, no stencil (GL_DEPTH_COMPONENT24)
};

// The most colour pictures one target draws into at once (outputs 0 to 3 of the shader)
const int kGLTargetMostColours = 4;

// What a target is made of: its size, the kind of each colour picture, the kind of depth, and the pictures it takes from other targets
struct GLTargetSpec
{
	int width = 0;                                                  // 1 to the card's most (16384 at the most here)
	int height = 0;
	GLTargetColour colour[kGLTargetMostColours] = { kGLTargetNone, kGLTargetNone, kGLTargetNone, kGLTargetNone };   // output 0 to 3; the first must be one, none after a none
	GLTargetDepth depth = kGLTargetNoDepth;

	// A picture TAKEN from another target instead of made: output n is the colour picture shareOutput[n] of target shareFrom[n] (0 for none: made new). Direct3D draws one picture on its
	// own at one time and as one of three at another (the distance picture: the shadows draw it alone, the surface pictures draw it with the other two), and this is how OpenGL does the
	// same: the same texture is a colour picture of two framebuffers. It must be the same kind and size. The target that made the picture keeps it: give back the sharing targets first (or
	// give them all back together with GLTarget_ReleaseAll; a picture a framebuffer still has is let go of by it when the picture goes).
	GLTargetId shareFrom[kGLTargetMostColours] = { 0, 0, 0, 0 };
	int shareOutput[kGLTargetMostColours] = { 0, 0, 0, 0 };
};

// Makes a target, its pictures filled with zeros (its depth is not: it holds nothing until it is cleared or the world's is copied into it). 0 (and the log says why) for a size that is not one, a picture kind the card can't draw into, or no room.
GLTargetId GLTarget_Create(const GLTargetSpec &spec);

// THE TARGETS THE LIGHTS AND THE SHADOWS NEED, made as Direct3D makes them (each says in the log what it fell back to). 0 when it can't be made, and the log says why.
//  - GLTarget_CreateDistancePicture: toyDepthTexture (d3d_render.cpp ToyMakeTargets): one R32F picture and an own D24S8 depth. The shadows draw into it alone.
//  - GLTarget_CreateSurfacePictures: SurfacePictures_Ready (surface_pictures.cpp): [0] R32F distance (taken from distance picture's output 0 when one is given, else made new), [1] RGB10A2
//    normals (RGBA8 when the card can't draw into RGB10A2), [2] RGBA8 texture colour with alpha, and an own D24S8 depth. One draw writes all three.
//  - GLTarget_CreateShadowMask: toyMaskTexture (ToyBestMaskFormat): one R16F picture (RGBA16F when the card can't draw into R16F) and an own D24S8 depth.
//  - GLTarget_CreateLightTotal: totalTexture (pixel_lights.cpp BestTotalFormat): one RG16F picture (RGBA16F when the card can't draw into RG16F), no depth.
// The size is the screen's in every use; a pass that needs the world's depth in one of them calls GLTarget_CopyWorldDepth.
GLTargetId GLTarget_CreateDistancePicture(int width, int height);
// The surface pictures' target: distance, normals and texture colour, with an own depth. Takes the distance from distancePicture's output 0 when one is given.
GLTargetId GLTarget_CreateSurfacePictures(int width, int height, GLTargetId distancePicture);
// The shadows' mask target: one picture and an own depth
GLTargetId GLTarget_CreateShadowMask(int width, int height);
// The lights' total target: one picture, no depth
GLTargetId GLTarget_CreateLightTotal(int width, int height);

// Whether a picture of this kind can be drawn into on this card, found by trying one (as Direct3D's CheckDeviceFormat is asked): so a caller can try its formats in order (RG16F, then
// RGBA16F) and use the first that works. The answer is kept.
bool GLTarget_CanDrawInto(GLTargetColour kind);

// Gives a target back (its pictures, its depth). A target that is bound goes back to the screen first. 0 and numbers that are not targets do nothing.
void GLTarget_Release(GLTargetId id);

// Gives every target back, for a device that is lost or the renderer ending, with the screen bound again.
void GLTarget_ReleaseAll(void);

// Draws into this target from now on: its pictures are the draw buffers (outputs 0 to 3 of the shader), the viewport is its whole size, and RenderGL_SetHalfPixelFor is told that size. Target 0 is the
// screen (GLTarget_BindScreen). False for a number that is not a target, and then nothing changed.
bool GLTarget_Bind(GLTargetId id);

// Back to the screen: the window's framebuffer, drawing into its back buffer, the viewport its whole size, RenderGL_SetHalfPixelFor told that size.
void GLTarget_BindScreen(void);

// The target bound now: 0 for the screen.
GLTargetId GLTarget_Bound(void);

// The texture of a colour picture, to read in a shader (OpenGL's name for it). 0 for a number that is not a target or an output that has no picture. Its filtering is point sampled and its
// edges clamped; a pass that wants another way sets it on the stage (RenderGL_SetStagePicture) or on its own sampler.
unsigned int GLTarget_Colour(GLTargetId id, int output);

// A colour picture as a POINTER, for the game's code that passes pictures around as pointers (Direct3D 9's IDirect3DTexture9 *, which surface_pictures.h and pixel_lights.cpp name on every
// renderer): a pointer that is the same for as long as the target lives and is never NULL for a picture that is there. NULL for a number that is not a target or an output that has no picture.
// The renderer that is handed such a pointer gives it back through GLTarget_TextureOfHandle, or GLTarget_WhichPicture for the target and the output. A pointer that is not one of these (a
// real Direct3D picture, NULL, anything) gives 0 and false.
void *GLTarget_PictureHandle(GLTargetId id, int output);
// The OpenGL texture a handle from GLTarget_PictureHandle stands for; 0 for a pointer that is not one of those
unsigned int GLTarget_TextureOfHandle(const void *handle);
// Which target and which output a handle from GLTarget_PictureHandle stands for. False, and nothing written, for a pointer that is not one of those.
bool GLTarget_WhichPicture(const void *handle, GLTargetId *id, int *output);

// The target's size. False (and nothing written) for the screen or a number that is not a target; the screen's is the window's (PlatformGL_Size).
bool GLTarget_Size(GLTargetId id, int *width, int *height);

// Clears one colour picture to a colour, as Direct3D's Clear does: whatever the colour write mask is, and with the scissor as it is. The mask is put back. The target does not need to be bound.
bool GLTarget_ClearColour(GLTargetId id, int output, float red, float green, float blue, float alpha);

// The world's depth, as the scene has it on the screen now, into this target's own depth, and a D24S8 target's stencil emptied to 0 (the window's stencil is not copied: no pass reads it, and
// copying it was slow on some cards; render_gl_targets.cpp, THE DEPTH COPIES, says how slow). The target has to be the screen's own size and have a depth. False, and the log says why, if it
// can't. The scissor is as it was afterwards (a copy ignores it). (Changed 2026-12-15 for the AvP port: the stencil was copied too.)
bool GLTarget_CopyWorldDepth(GLTargetId id);

// The same from one target's depth into another's, the two the same size and both with a depth: the world's depth read once from the window and handed on, as the shadows' mask takes it from
// the surface pictures' copy (render_gl_shadows.cpp, ShadowMarks_MaskBegin). Added 2026-12-15 for the AvP port. False, and the log says why, if it can't.
bool GLTarget_CopyDepth(GLTargetId from, GLTargetId to);

// The screen's colours as they are now, into one of this target's colour pictures (Direct3D's StretchRect of the screen: the frame picture the lights and the water read). A size that is not the
// screen's is stretched (point sampled, or smoothed when smooth is true). The scissor is as it was afterwards.
bool GLTarget_CopyScreenToColour(GLTargetId id, int output, bool smooth);

// One target's first colour picture into another's (StretchRect between pictures), stretched when the sizes differ; either may be the screen (0, its colours). The scissor is as it was afterwards.
bool GLTarget_Copy(GLTargetId from, GLTargetId to, bool smooth);

#endif   // RENDER_GL_TARGETS_H
