// editorBall.vsh.glsl: shaders/editorBall.vsh in GLSL, for the OpenGL renderer's drawing of the level editor's Sky Map balls (3dc/editor_sky_map.h says what the balls are for). Written
// 2026-12-16 for the AvP port. The HLSL file says the same maths and says why; this is it word for word, with the projection read down its columns as starGlobe.vsh.glsl reads it.
//
// Each corner comes already turned into the camera's view (3dc/editor_sky_map.cpp, by the game's ViewMatrix with up turned over, as the editor's triangles are). This puts it on the screen
// with the game's projection, and hands the pixel shader the corner's place in the view. Spread across the square or the face, that place is the way each pixel looks from the eye, which
// is the view's 0, 0, 0.

in vec4 Position;   // the corner's place in the camera's view (a corner of three numbers gets w = 1)

uniform vec4 ProjectionDown[4];   // register(c0): the game's projection (d3d.matProjection), read down its columns: Direct3D's mul(Position, Projection) is a dot with each of them (render_gl_editor_sky_map.cpp sets c0 to c3)

out vec4 vDiffuse;
out vec4 vSpecular;
out vec2 vTexture0;
out vec3 vLook;   // the corner's place in the camera's view: the way the eye looks at it

void main()
{
	gl_Position = FromDirect3D(vec4(dot(Position, ProjectionDown[0]), dot(Position, ProjectionDown[1]), dot(Position, ProjectionDown[2]), dot(Position, ProjectionDown[3])));
	vDiffuse = vec4(1.0);
	vSpecular = vec4(0.0);
	vTexture0 = vec2(0.0);
	vLook = Position.xyz;
}
