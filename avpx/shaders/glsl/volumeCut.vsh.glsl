// volumeCut.vsh.glsl: Finishes each corner of a kept shadow prism every frame: the game's own cut to whole numbers, then the ray from the light, near end just past the corner and far end far along it, so the prism stays in step with its wall.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/volumeCut.vsh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, a kept prism would drift from the wall it belongs to as the camera moves.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/volumeCut.vsh.glsl for the effect volumeCut (made in avpx/renderer/shared/render_start.cpp).
//
// Finishes a kept shadow prism's corner each frame, the same way the prisms built each frame are made (-keptsnap; avpx/renderer/direct3d9/shadow_volumes_card.cpp
// says why). The game cuts every corner of the walls it draws down to a whole number, towards zero, in the view's numbers, so a wall on the
// screen is up to a unit away from where the world says. A prism's near end has to stay in step with its wall, so this makes the same cut and
// then does what ToyAddPrism does with a corner: a ray from the light through the corner, the near end a little past the corner along it, and
// the far end much further along it from the light. A corner holds the wall's corner in the world, and one number (w) saying which end it is
// and how far along (KeptCorner).
//
// THE GAME'S NUMBERS. Direct3D's file takes them in registers: the view as three float4s (c0 to c2), the projection read down its columns
// (c3 to c6) and the light (c7). The OpenGL loader sends one number or one matrix for each uniform, so here the view is one matrix whose first
// three rows are those three lines (the fourth is not read), and the projection is the game's own matrix: "onList * Projection" is the HLSL's
// four dot()s with its columns. The game's numbers for them are 0 LightOnList, 1 Projection, 2 WorldToView (the names' order).
//
// WHY WHAT IT HANDS ON HAS ALPHA 1: as volume.vsh.glsl says. The effect puts this with pixel.psh.glsl, which throws away a pixel with no alpha,
// and a prism's pixel thrown away would mark nothing in the stencil.

uniform vec4 LightOnList;   // x y z: where this prism is cast from, in the numbers polygons are drawn in. w: 1 to leave far ends uncut
uniform mat4 Projection;    // the game's projection
uniform mat4 WorldToView;   // the game's ViewMatrix: its lines for x, y and z as the first three rows

// Position: the corner's place (a corner with three numbers gets w = 1), from the game's buffer.
in vec4 Position;

// vDiffuse: the corner's colour, the game's light on it, handed on to the pixel shader.
out vec4 vDiffuse;
// vSpecular: the corner's glint (its specular colour), handed on to the pixel shader.
out vec4 vSpecular;
// vTexture0: where this corner is on the picture, handed on to the pixel shader.
out vec2 vTexture0;

const float kFarMark = 1000.0;   // the same as kKeptCornerFarMark

// A ray one unit long. A corner that lands right on the light has no direction, and this gives it a harmless short ray and not a number that
// isn't real.
vec3 RayTo(vec3 place)
{
	vec3 fromLight = place - LightOnList.xyz;
	return fromLight / sqrt(max(dot(fromLight, fromLight), 0.0001));
}

// main: Finishes each corner of a kept shadow prism every frame: the game's own cut to whole numbers, then the ray from the light, near end just past the corner and far end far along it, so the prism stays in step with its wall.
void main()
{
	vec4 world = vec4(Position.xyz, 1.0);
	// each of the view's lines with the place, as the HLSL's three dot()s
	vec3 view = (WorldToView * world).xyz;
	vec3 cut = trunc(view);

	// y is turned over, as D3D_ZBufferedGouraudTexturedPolygon_Output does
	vec3 wall = vec3(cut.x, -cut.y, cut.z);
	vec3 ray = RayTo(wall);

	// A far end is marked by a number below minus kFarMark. Anything else is how far past the wall's corner the near end starts.
	float isFar = (Position.w < -kFarMark) ? 1.0 : 0.0;

	vec3 nearEnd = wall + ray * Position.w;
	vec3 farRay = mix(ray, RayTo(vec3(view.x, -view.y, view.z)), LightOnList.w);
	vec3 farEnd = LightOnList.xyz + farRay * (-Position.w - kFarMark);

	vec4 onList = vec4(mix(nearEnd, farEnd, isFar), 1.0);

	vDiffuse = vec4(1.0);
	vSpecular = vec4(0.0, 0.0, 0.0, 1.0);
	vTexture0 = vec2(0.0);
	gl_Position = FromDirect3D(onList * Projection);
}
