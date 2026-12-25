// waterfall.vsh.glsl: Lays out AvPx's waterfall sheets on the card: one 16 by 16 grid made once, placed per sheet by its own grid of squares and given the sheet's picture run down by its scroll.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/waterfall.vsh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, waterfalls would not be drawn on the card.
// Loaded by avpx/renderer/opengl/render_gl_fall.cpp (the card layer), drawn with pixel.psh.glsl.
//
// One small grid of 16 x 16 corners is the only shape, made once. Each sheet is one draw of it: this puts each corner where the sheet's own grid of cols x rows squares
// puts it, and gives it the sheet's picture, run down by its scroll. A sheet with fewer squares than the grid uses only its first cols x rows of them: every corner past
// its last column or row lands on that last one, so the squares past it fold flat and draw nothing.

in vec4 Grid;   // the corner's place in the grid: 0 to 15 along the lip (x) and 0 to 15 down (y)

uniform vec4 WorldToView[3];      // the game's ViewMatrix, a line for each of x, y and z
uniform vec4 ProjectionDown[4];   // the game's projection, read down its columns
uniform vec4 Place;               // x: the lip's start, along it; y: the sheet's top; z: where the sheet stands across the lip; w: 0 when the lip runs along x, 1 when along z
uniform vec4 Size;                // x: the lip's length; y: the sheet's height; z, w: its squares along and down (cols, rows)
uniform vec4 Picture;             // x, y: the picture's u and v at the sheet's first corner; z, w: how much u and v grow for each unit along and down
uniform vec4 Colour;              // red, green, blue (0 to 1) and the sheet's see-through, its alpha (0 to 1)

// vDiffuse: the corner's colour, the game's light on it, handed on to the pixel shader.
out vec4 vDiffuse;
// vSpecular: the corner's glint (its specular colour), handed on to the pixel shader.
out vec4 vSpecular;
// vTexture0: where this corner is on the picture, handed on to the pixel shader.
out vec2 vTexture0;

// main: Lays out AvPx's waterfall sheets on the card: one 16 by 16 grid made once, placed per sheet by its own grid of squares and given the sheet's picture run down by its scroll.
void main()
{
	// The corner, from the sheet's first corner: along the lip and down. Past the sheet's own last column or row it stays on that last one
	vec2 cell = min(Grid.xy, Size.zw);
	vec2 from = Size.xy * cell / Size.zw;

	float along = Place.x + from.x;
	vec4 world = Place.w < 0.5 ? vec4(along, Place.y + from.y, Place.z, 1.0) : vec4(Place.z, Place.y + from.y, along, 1.0);
	vec3 view = vec3(dot(world, WorldToView[0]), dot(world, WorldToView[1]), dot(world, WorldToView[2]));
	vec4 onList = vec4(view.x, -view.y, view.z, 1.0);

	gl_Position = FromDirect3D(vec4(dot(onList, ProjectionDown[0]), dot(onList, ProjectionDown[1]), dot(onList, ProjectionDown[2]), dot(onList, ProjectionDown[3])));
	vDiffuse = Colour;
	vSpecular = vec4(0.0);
	vTexture0 = vec2(Picture.x + from.x * Picture.z, Picture.y + from.y * Picture.w);
}
