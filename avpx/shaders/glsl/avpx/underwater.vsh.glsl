// underwater.vsh.glsl: Vertex half of the under-water look (shared with underwaterEase.psh): places the one picture laid over the whole screen, moved half a pixel so the frame's copy is read exactly.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/underwater.vsh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the under-water picture would not be placed.
// Loaded by avpx/renderer/opengl/render_gl_underwater.cpp (the card layer), drawn with underwaterHalf, underwaterEase and underwaterTone.
// Written 2026-12-15 for the AvP port.
//
// The corners of the pictures laid over the screen: each comes as it stands on the screen already (x and y from -1 to 1, y up) with its depth in Direct3D's 0 to 1, and its
// place on the frame's copy (0 to 1 across and down, the top left 0, 0). The HLSL files move each corner half a pixel up and left (Nudge, their HalfPixel) because Direct3D 9
// puts a pixel's middle on a whole number; FromDirect3D below moves it the other way by the same half pixel, so a corner lands where Direct3D's did: on the pixel's edge, the copy
// read one for one.

in vec3 Corner;     // x, y (-1 to 1) and the depth, 0 to 1
in vec2 Picture;    // the place on the frame's copy, 0, 0 at the top left

uniform vec4 Nudge;   // c0: x: less one pixel's width; y: one pixel's height; both as a share of the -1 to 1 screen

// vDiffuse: the corner's colour, the game's light on it, handed on to the pixel shader.
out vec4 vDiffuse;
// vSpecular: the corner's glint (its specular colour), handed on to the pixel shader.
out vec4 vSpecular;
// vTexture0: where this corner is on the picture, handed on to the pixel shader.
out vec2 vTexture0;

// main: Vertex half of the under-water look (shared with underwaterEase.psh): places the one picture laid over the whole screen, moved half a pixel so the frame's copy is read exactly.
void main()
{
	gl_Position = FromDirect3D(vec4(Corner.x + Nudge.x, Corner.y + Nudge.y, Corner.z, 1.0));
	vDiffuse = vec4(1.0);
	vSpecular = vec4(0.0);
	vTexture0 = Picture;
}
