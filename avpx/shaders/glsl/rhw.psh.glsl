// rhw.psh.glsl: Pixel half of the already-transformed (screen-space) vertex draws: gives the vertex colour as it is.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/rhw.psh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, those draws would have no pixel shader.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/rhw.psh.glsl for the effect rhw (made in avpx/renderer/shared/render_start.cpp).
//
// The pixel shader for corners already on the screen: the corners' colour alone. The HLSL names a picture (Tex0) and never reads it, so
// Direct3D's compiler drops it; it is not named here either, so the constants are numbered the same.

// vDiffuse: the corner's colour, the game's light on it, from the vertex shader, blended across the triangle.
in vec4 vDiffuse;

// Color: the pixel's colour, as the pixel shader gives it.
out vec4 Color;

// main: Fetch texture and blend with constant color
void main()
{
	Color = AlphaTested(vDiffuse);
}
