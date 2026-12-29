// rain.psh.glsl: AvPx's rain in the world, its pixels: the colour and see-through the drop's corners were given, and nothing else (no picture is read).
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/rain.psh, which says why the rain has a pixel shader of its own.
// Without it, the rain would be drawn with the game's main pixel shader (pixel.psh.glsl) and the white picture, as it was on OpenGL until this file.
// Loaded by avpx/renderer/opengl/render_gl_rain.cpp (the card layer), with avpx/shaders/glsl/avpx/rain.vsh.glsl.
// Written 2026-12-29 for the AvP port.

// vDiffuse: the drop's colour and see-through, from the vertex shader, blended across the triangle.
in vec4 vDiffuse;
// vSpecular and vTexture0: handed on by every card-layer vertex shader; the rain reads neither.
in vec4 vSpecular;
in vec2 vTexture0;

// Color: the pixel's colour, as the pixel shader gives it.
out vec4 Color;

// main: the drop's own colour, with the alpha test the game has asked for, as every pixel of the game is drawn (AlphaTested: the card layer's helpers)
void main()
{
	Color = AlphaTested(vDiffuse);
}
