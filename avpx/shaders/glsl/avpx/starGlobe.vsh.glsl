// starGlobe.vsh.glsl: shaders/starGlobe.vsh in GLSL, for the OpenGL renderer's own drawing of the star globe (3dc/render_gl_star_globe.cpp; render_gl_card.h says how a file of this
// folder is read). Written 2026-12-15 for the AvP port. The HLSL file says the same maths and says why; this is it word for word, with the register as a name.
//
// Each corner comes already turned into the eye's view (3dc/star_globe_data.cpp, by the game's view with up turned over, as the game's own polygons are). This puts it on the screen with
// the game's projection, and hands the pixel shader the corner's place in the view. Spread across the face, that place is the way each pixel looks from the eye, which is the view's 0, 0, 0
// (starGlobe.psh.glsl turns it into the world).

in vec3 Position;   // the corner's place in the eye's view

uniform vec4 ProjectionDown[4];   // the game's projection (d3d.matProjection), read down its columns: Direct3D's mul(Position, Projection) is a dot with each

out vec4 vDiffuse;
out vec4 vSpecular;
out vec2 vTexture0;
out vec3 vLook;   // the corner's place in the eye's view: the way the eye looks at it

void main()
{
	vec4 place = vec4(Position, 1.0);

	gl_Position = FromDirect3D(vec4(dot(place, ProjectionDown[0]), dot(place, ProjectionDown[1]), dot(place, ProjectionDown[2]), dot(place, ProjectionDown[3])));
	vDiffuse = vec4(1.0);
	vSpecular = vec4(0.0);
	vTexture0 = vec2(0.0);
	vLook = Position;
}
