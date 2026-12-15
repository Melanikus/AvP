// underwaterEase.psh.glsl: shaders/underwaterEase.psh in GLSL, the place's tone eased (3dc/render_gl_underwater.cpp). Written 2026-12-15 for the AvP port. The HLSL file says
// the same maths and says why: the frame, halved down to a few pixels each way, drawn over the last frames' with a share that follows the time, so the water's colour follows
// what is behind it as the eye moves without flickering. The game blends what this gives over the eased picture by its alpha.
//
// Tex3 is the newest picture, halved down: the card's own, so its first row is the bottom (render_gl_targets.h) and it is read at 1 less v, as the look's is.

in vec2 vTexture0;

out vec4 Color;

uniform sampler2D Tex3;   // Newest
uniform vec4 Take;        // x: how much of it to take this frame, 0 to 1; the rest stays as it was

void main()
{
	Color = AlphaTested(vec4(texture(Tex3, vec2(vTexture0.x, 1.0 - vTexture0.y)).rgb, Take.x));
}
