// render_gl_targets.h: pictures the OpenGL renderer draws INTO, and back to the screen (written 2026-12-15 by Melanikus for the AvP port).
//
// WHY. The game's lights, shadows, water and the like draw into pictures and read them back as pictures: Direct3D's device->SetRenderTarget, CreateTexture(D3DUSAGE_RENDERTARGET),
// StretchRect (3dc/surface_pictures.cpp, pixel_lights.cpp, d3d_render.cpp's shadow pass, underwater_view.cpp, sun_light.cpp). OpenGL does it with framebuffer objects, and this file is
// the whole of that for the OpenGL renderer, so the passes that need it call these and no OpenGL of their own for pictures.
//
// THE SCREEN STAYS THE WINDOW. The scene is drawn into the window's own framebuffer, as it always was, and "the screen" here (target 0) is that framebuffer. A picture can't borrow the
// window's depth and stencil, which Direct3D lets every target share, so the world's depth and stencil are COPIED into a picture's own depth when a pass asks (GLTarget_CopyWorldDepth),
// at the moment it asks, which is the moment Direct3D would have used them. Going back to the screen leaves its depth and stencil as the scene left them.
//
// THE WAY UP. A picture is stored the way OpenGL draws: its first row is the BOTTOM of what was drawn, so the fragment at gl_FragCoord (x, y) is at texel (x / width, y / height) with
// y up. Nothing here flips it. (Direct3D's v goes down: a shader that reads a picture with Direct3D's v reads it at 1 - v.)
//
// THE SIZE OF A DRAW. Binding a target sets the viewport to the target's whole size (as Direct3D's SetRenderTarget does), and calls the bind hook with that size: the places that use a
// draw's size (the half pixel Direct3D's shaders are built around) hear it there, and again, with the screen's size, when the screen is bound again.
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

const int kGLTargetMostColours = 4;

struct GLTargetSpec
{
	int width = 0;                                                  // 1 to the card's most (16384 at the most here)
	int height = 0;
	GLTargetColour colour[kGLTargetMostColours] = { kGLTargetNone, kGLTargetNone, kGLTargetNone, kGLTargetNone };   // output 0 to 3; the first must be one, none after a none
	GLTargetDepth depth = kGLTargetNoDepth;
};

// Makes a target, its pictures filled with zeros (its depth is not: it holds nothing until it is cleared or the world's is copied into it). 0 (and the log says why) for a size that is not one, a picture kind the card can't draw into, or no room.
GLTargetId GLTarget_Create(const GLTargetSpec &spec);

// Whether a picture of this kind can be drawn into on this card, found by trying one (as Direct3D's CheckDeviceFormat is asked): so a caller can try its formats in order (RG16F, then
// RGBA16F) and use the first that works. The answer is kept.
bool GLTarget_CanDrawInto(GLTargetColour kind);

// Gives a target back (its pictures, its depth). A target that is bound goes back to the screen first. 0 and numbers that are not targets do nothing.
void GLTarget_Release(GLTargetId id);

// Gives every target back, for a device that is lost or the renderer ending, with the screen bound again.
void GLTarget_ReleaseAll(void);

// Draws into this target from now on: its pictures are the draw buffers (outputs 0 to 3 of the shader), the viewport is its whole size, and the bind hook is told that size. Target 0 is the
// screen (GLTarget_BindScreen). False for a number that is not a target, and then nothing changed.
bool GLTarget_Bind(GLTargetId id);

// Back to the screen: the window's framebuffer, drawing into its back buffer, the viewport its whole size, the bind hook told that size.
void GLTarget_BindScreen(void);

// The target bound now: 0 for the screen.
GLTargetId GLTarget_Bound(void);

// Called every time a target or the screen is bound, with that target's size in pixels (before any draw into it). A renderer that has a draw's size to hear puts its function here once, at
// its start. NULL for none (the starting state).
typedef void (*GLTargetBindHook)(int width, int height);
void GLTarget_SetBindHook(GLTargetBindHook hook);

// The texture of a colour picture, to read in a shader (OpenGL's name for it). 0 for a number that is not a target or an output that has no picture. Its filtering is point sampled and its
// edges clamped; a pass that wants another way sets it on the stage (RenderGL_SetStagePicture) or on its own sampler.
unsigned int GLTarget_Colour(GLTargetId id, int output);

// The target's size. False (and nothing written) for the screen or a number that is not a target; the screen's is the window's (PlatformGL_Size).
bool GLTarget_Size(GLTargetId id, int *width, int *height);

// Clears one colour picture to a colour, as Direct3D's Clear does: whatever the colour write mask is, and with the scissor as it is. The mask is put back. The target does not need to be bound.
bool GLTarget_ClearColour(GLTargetId id, int output, float red, float green, float blue, float alpha);

// The world's depth and stencil, as the scene has them on the screen now, into this target's own depth (or depth and stencil: a D24S8 one gets both, a D24X8 one the depth only). The target
// has to be the screen's own size and have a depth. False, and the log says why, if it can't. The scissor is as it was afterwards (a copy ignores it).
bool GLTarget_CopyWorldDepth(GLTargetId id);

// The screen's colours as they are now, into one of this target's colour pictures (Direct3D's StretchRect of the screen: the frame picture the lights and the water read). A size that is not the
// screen's is stretched (point sampled, or smoothed when smooth is true). The scissor is as it was afterwards.
bool GLTarget_CopyScreenToColour(GLTargetId id, int output, bool smooth);

// One target's first colour picture into another's (StretchRect between pictures), stretched when the sizes differ; either may be the screen (0, its colours). The scissor is as it was afterwards.
bool GLTarget_Copy(GLTargetId from, GLTargetId to, bool smooth);

#endif   // RENDER_GL_TARGETS_H
