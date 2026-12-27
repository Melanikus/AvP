// volume.vsh.glsl: Puts a kept shadow prism on the screen with one matrix (the prism's corners stay on the card in world numbers); no colour, only the stencil is marked.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/volume.vsh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the kept shadow volumes could not be drawn (they would have to be rebuilt each frame).
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/volume.vsh.glsl for the effect volume (made in avpx/renderer/shared/render_start.cpp).
//
// Puts a shadow prism's corner on the screen: its place times one matrix. A kept prism's corners stay on the card in the world's numbers, and
// the matrix takes them straight to the screen (avpx/renderer/shared/shadow_volumes.cpp). A prism made this frame is in the numbers the level's polygons are
// drawn in, and the matrix is the game's projection. A prism only marks the stencil, so it has no colour of its own.
//
// WHY WHAT IT HANDS ON HAS ALPHA 1. The effect puts this shader with pixel.psh.glsl, as Direct3D's puts volume.vsh with pixel.psh. Direct3D
// draws a prism with no pixel shader at all and no alpha test. pixel.psh.glsl ends with AlphaTested, which throws away a pixel with no alpha,
// and a pixel thrown away changes nothing in the stencil: no shadow would ever be marked. So the glint handed on has alpha 1, and every pixel
// of a prism reaches the stencil. Its colour goes nowhere: a prism is drawn with the colour writes off.

// WorldToClip: volume.vsh: puts a kept shadow prism on the screen. Without it the kept shadow volumes could not be drawn (they would have to be rebuilt each frame). Its corners stay on the card in the world's numbers, so all that changes from frame to frame is this one matrix, which takes a place in the world straight to the screen. See avpx/renderer/shared/shadow_volumes.cpp. A prism only marks the stencil, so it has no colour.
uniform mat4 WorldToClip;

// Position: the corner's place (a corner with three numbers gets w = 1), from the game's buffer.
in vec4 Position;

// vDiffuse: the corner's colour, the game's light on it, handed on to the pixel shader.
out vec4 vDiffuse;
// vSpecular: the corner's glint (its specular colour), handed on to the pixel shader.
out vec4 vSpecular;
// vTexture0: where this corner is on the picture, handed on to the pixel shader.
out vec2 vTexture0;

// main: Puts a kept shadow prism on the screen with one matrix (the prism's corners stay on the card in world numbers); no colour, only the stencil is marked.
void main()
{
	vDiffuse = vec4(1.0);
	vSpecular = vec4(0.0, 0.0, 0.0, 1.0);
	vTexture0 = vec2(0.0);
	gl_Position = FromDirect3D(Position * WorldToClip);
}
