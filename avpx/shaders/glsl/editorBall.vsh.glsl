// editorBall.vsh.glsl: The Sky Map balls' vertex shader: puts each corner on the screen with the game's projection and hands on its place in the camera's view.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/editorBall.vsh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the Sky Map's balls would not be placed.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/editorBall.vsh.glsl for the effects editorBall (made in avpx/renderer/direct3d9/editor_sky_map.cpp); editorBall (made in avpx/renderer/opengl/render_gl_editor_sky_map.cpp).
//
// Each corner comes already turned into the camera's view (avpx/renderer/direct3d9/editor_sky_map.cpp, by the game's ViewMatrix with up turned over, as the editor's triangles are). This puts it on the screen
// with the game's projection, and hands the pixel shader the corner's place in the view. Spread across the square or the face, that place is the way each pixel looks from the eye, which
// is the view's 0, 0, 0.

in vec4 Position;   // the corner's place in the camera's view (a corner of three numbers gets w = 1)

uniform vec4 ProjectionDown[4];   // register(c0): the game's projection (d3d.matProjection), read down its columns: Direct3D's mul(Position, Projection) is a dot with each of them (render_gl_editor_sky_map.cpp sets c0 to c3)

// vDiffuse: the corner's colour, the game's light on it, handed on to the pixel shader.
out vec4 vDiffuse;
// vSpecular: the corner's glint (its specular colour), handed on to the pixel shader.
out vec4 vSpecular;
// vTexture0: where this corner is on the picture, handed on to the pixel shader.
out vec2 vTexture0;
out vec3 vLook;   // the corner's place in the camera's view: the way the eye looks at it

// main: takes one corner (in the camera's view); gives its place on the screen and, as Look, its place in the view.
void main()
{
	gl_Position = FromDirect3D(vec4(dot(Position, ProjectionDown[0]), dot(Position, ProjectionDown[1]), dot(Position, ProjectionDown[2]), dot(Position, ProjectionDown[3])));
	vDiffuse = vec4(1.0);
	vSpecular = vec4(0.0);
	vTexture0 = vec2(0.0);
	vLook = Position.xyz;
}
