// starGlobe.vsh.glsl: Vertex half of the star globe: puts each corner on the screen with the game's projection and hands on its place in the eye's view, which is the way each pixel looks.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/starGlobe.vsh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the globe would not be placed on the screen.
// Loaded by avpx/renderer/opengl/render_gl_star_globe.cpp (the card layer), drawn with starGlobe.psh.glsl.
// Written 2026-12-15 for the AvP port.
//
// Each corner comes already turned into the eye's view (avpx/game/weather-water/star_globe_data.cpp, by the game's view with up turned over, as the game's own polygons are). This puts it on the screen with
// the game's projection, and hands the pixel shader the corner's place in the view. Spread across the face, that place is the way each pixel looks from the eye, which is the view's 0, 0, 0
// (starGlobe.psh.glsl turns it into the world).

in vec3 Position;   // the corner's place in the eye's view

uniform vec4 ProjectionDown[4];   // the game's projection (d3d.matProjection), read down its columns: Direct3D's mul(Position, Projection) is a dot with each

// vDiffuse: the corner's colour, the game's light on it, handed on to the pixel shader.
out vec4 vDiffuse;
// vSpecular: the corner's glint (its specular colour), handed on to the pixel shader.
out vec4 vSpecular;
// vTexture0: where this corner is on the picture, handed on to the pixel shader.
out vec2 vTexture0;
out vec3 vLook;   // the corner's place in the eye's view: the way the eye looks at it

// main: Vertex half of the star globe: puts each corner on the screen with the game's projection and hands on its place in the eye's view, which is the way each pixel looks.
void main()
{
	vec4 place = vec4(Position, 1.0);

	gl_Position = FromDirect3D(vec4(dot(place, ProjectionDown[0]), dot(place, ProjectionDown[1]), dot(place, ProjectionDown[2]), dot(place, ProjectionDown[3])));
	vDiffuse = vec4(1.0);
	vSpecular = vec4(0.0);
	vTexture0 = vec2(0.0);
	vLook = Position;
}
