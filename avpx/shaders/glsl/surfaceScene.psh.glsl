// surfaceScene.psh.glsl: Pixel half of the level's fixed-buffer walls drawn into the scene: the texture times the light plus the highlight, the same sum as pixel.psh.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/surfaceScene.psh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the fixed buffer's walls could not be drawn by surfaceScene.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/surfaceScene.psh.glsl for the effect surfaceScene (made in avpx/renderer/shared/render_start.cpp).
//

// Tex0: the polygon's own picture.
uniform sampler2D Tex0;

// vDiffuse: the corner's colour, the game's light on it, from the vertex shader, blended across the triangle.
in vec4 vDiffuse;
// vSpecular: the corner's glint (its specular colour), from the vertex shader, blended across the triangle.
in vec4 vSpecular;
// vTexture0: where this corner is on the picture, from the vertex shader, blended across the triangle.
in vec2 vTexture0;

// Color: the pixel's colour, as the pixel shader gives it.
out vec4 Color;

// main: Pixel half of the level's fixed-buffer walls drawn into the scene: the texture times the light plus the highlight, the same sum as pixel.psh (its own twin because a card will not join model 2 to model 3).
void main()
{
	Color = AlphaTested(texture(Tex0, vTexture0) * vDiffuse + vSpecular);
}
