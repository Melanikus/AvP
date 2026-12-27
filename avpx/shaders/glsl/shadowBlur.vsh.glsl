// shadowBlur.vsh.glsl: Vertex shader for one rectangle over the whole screen (corners already at the screen's edges); used by every full-screen pass: the lights, the sun, the black hole, the sky's bodies, the aurora, the echo, the shadows' softening.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/shadowBlur.vsh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, none of those passes could be drawn.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/shadowBlur.vsh.glsl for the effects lightTotal, lightShare, lightOne, lightOneEcho, lightOneEchoWaves, lightLampShine and 9 more (made in avpx/renderer/shared/render_start.cpp).
//

// Position: the corner's place (a corner with three numbers gets w = 1), from the game's buffer.
in vec4 Position;
// Texture0: where the corner is on the picture, from the game's buffer.
in vec2 Texture0;

// vTexture0: where this corner is on the picture, handed on to the pixel shader.
out vec2 vTexture0;

// main: Vertex shader for one rectangle over the whole screen (corners already at the screen's edges); used by every full-screen pass: the lights, the sun, the black hole, the sky's bodies, the aurora, the echo, the shadows' softening.
void main()
{
	gl_Position = FromDirect3D(vec4(Position.xy, 0.0, 1.0));
	vTexture0 = Texture0;
}
