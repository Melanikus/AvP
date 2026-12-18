// underwater.vsh.glsl: shaders/underwater.vsh and underwaterTone.vsh in GLSL, for the OpenGL renderer's own drawing of the look under AvPx's water (3dc/render_gl_underwater.cpp).
// Written 2026-12-15 for the AvP port. The HLSL files say the same maths and say why; this is it word for word, with the register as a name.
//
// The corners of the pictures laid over the screen: each comes as it stands on the screen already (x and y from -1 to 1, y up) with its depth in Direct3D's 0 to 1, and its
// place on the frame's copy (0 to 1 across and down, the top left 0, 0). The HLSL files move each corner half a pixel up and left (Nudge, their HalfPixel) because Direct3D 9
// puts a pixel's middle on a whole number; FromDirect3D below moves it the other way by the same half pixel, so a corner lands where Direct3D's did: on the pixel's edge, the copy
// read one for one.

in vec3 Corner;     // x, y (-1 to 1) and the depth, 0 to 1
in vec2 Picture;    // the place on the frame's copy, 0, 0 at the top left

uniform vec4 Nudge;   // c0: x: less one pixel's width; y: one pixel's height; both as a share of the -1 to 1 screen

out vec4 vDiffuse;
out vec4 vSpecular;
out vec2 vTexture0;

void main()
{
	gl_Position = FromDirect3D(vec4(Corner.x + Nudge.x, Corner.y + Nudge.y, Corner.z, 1.0));
	vDiffuse = vec4(1.0);
	vSpecular = vec4(0.0);
	vTexture0 = Picture;
}
