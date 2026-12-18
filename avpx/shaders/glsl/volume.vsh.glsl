// volume.vsh.glsl: shaders/volume.vsh in GLSL, for the OpenGL renderer (3dc/render_gl.cpp, THE RULES FOR A GLSL FILE). Written 2026-12-15 for
// the AvP port.
//
// Puts a shadow prism's corner on the screen: its place times one matrix. A kept prism's corners stay on the card in the world's numbers, and
// the matrix takes them straight to the screen (3dc/shadow_volumes.cpp). A prism made this frame is in the numbers the level's polygons are
// drawn in, and the matrix is the game's projection. A prism only marks the stencil, so it has no colour of its own.
//
// WHY WHAT IT HANDS ON HAS ALPHA 1. The effect puts this shader with pixel.psh.glsl, as Direct3D's puts volume.vsh with pixel.psh. Direct3D
// draws a prism with no pixel shader at all and no alpha test. pixel.psh.glsl ends with AlphaTested, which throws away a pixel with no alpha,
// and a pixel thrown away changes nothing in the stencil: no shadow would ever be marked. So the glint handed on has alpha 1, and every pixel
// of a prism reaches the stencil. Its colour goes nowhere: a prism is drawn with the colour writes off.

uniform mat4 WorldToClip;

in vec4 Position;

out vec4 vDiffuse;
out vec4 vSpecular;
out vec2 vTexture0;

void main()
{
	vDiffuse = vec4(1.0);
	vSpecular = vec4(0.0, 0.0, 0.0, 1.0);
	vTexture0 = vec2(0.0);
	gl_Position = FromDirect3D(Position * WorldToClip);
}
