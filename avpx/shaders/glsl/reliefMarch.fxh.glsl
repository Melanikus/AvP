// reliefMarch.fxh.glsl: The walk that makes a flat polygon look carved: it finds the spot of a depth map the eye really sees, in a fixed number of steps a file cannot lengthen.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/reliefMarch.fxh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, s fixed steps a depth map read from a file could make one pixel's walk as long as it liked.
// Taken in by #include in reliefMain.psh.glsl, surfaceRelief.psh.glsl.
//
// WHAT DIFFERS FROM THE HLSL, and why:
// - Pictures by register: the HLSL's ReliefHeight (s2) is Tex2.
// - ddx and ddy are dFdx and dFdy, and tex2Dgrad is textureGrad. OpenGL's dFdy goes up the screen where Direct3D's ddy goes down it: the walk
//   uses the two slopes only together (one pixel's move on the wall against its move on the picture), so the sign cancels out, and a slope
//   handed to textureGrad picks the same copy of the picture either way.
// - HLSL's [loop] hints are left out: GLSL has none, and the loops are the same.
// Nothing here comes from a file's say-so: the number of steps is fixed below, and the depth is clamped before it gets here.

uniform sampler2D Tex2;           // ReliefHeight, register(s2): the depth map, or the flat picture, whose alpha of 0 means "there's no depth here"
uniform vec4 WorldAxes[3];        // register(c0): the world's x, y and z directions, as the camera sees them
uniform vec4 ReliefSettings;      // register(c3): x the depth, as a fraction of a picture's width (0 means no walk at all); y +1 white is the polygon's level, -1 black is; z +1 or -1, which way the normal map's tilt goes

const int   kReliefEvenSteps  = 16;       // the first search
const int   kReliefHalvings   = 6;        // the second search
const float kReliefLeastSlant = 0.2;      // seen this close to edge-on or closer, the line is treated as if it were at this slant
const float kReliefMostDeeper = 400.0;    // the most a pixel's place can move in the world, in the game's units, which are millimetres
const float kReliefMostShift  = 1.0;      // the furthest the walk can go along the picture, which is one whole picture

// What the walk found
struct ReliefHit
{
	vec2 place;           // where on the picture to read the colour and the normal
	vec3 viewPosition;    // where that spot is, as the camera sees it
	vec2 dx;              // how much the picture moves across one pixel of the screen, for reading it
	vec2 dy;
};

// The three directions of the picture on this polygon, in the world. False if it hasn't got them: a surface with no direction of its own, or a
// polygon with no tangent.
bool PictureDirections(vec3 normal, vec4 tangent, out vec3 straightOut, out vec3 alongU, out vec3 alongV)
{
	straightOut = vec3(0.0, 0.0, 0.0);
	alongU      = vec3(0.0, 0.0, 0.0);
	alongV      = vec3(0.0, 0.0, 0.0);

	float normalSize = dot(normal, normal);

	if (normalSize <= 0.0 || abs(tangent.w) < 0.5)
	{
		return false;
	}

	straightOut = normal / sqrt(normalSize);
	alongU      = tangent.xyz - straightOut * dot(straightOut, tangent.xyz);

	float uSize = dot(alongU, alongU);

	if (uSize <= 0.000001)
	{
		return false;
	}

	alongU = alongU / sqrt(uSize);
	alongV = tangent.w * cross(straightOut, alongU);

	return true;
}

// Turns a direction in the world into the same direction as the camera sees it
vec3 ReliefToCamera(vec3 world)
{
	return world.x * WorldAxes[0].xyz + world.y * WorldAxes[1].xyz + world.z * WorldAxes[2].xyz;
}

// How far below the polygon the surface lies at this spot, from 0 at the polygon to 1 at the deepest
float ReliefSink(vec2 place, vec2 dx, vec2 dy)
{
	vec4  height = textureGrad(Tex2, place, dx, dy);
	float sink   = (ReliefSettings.y > 0.0) ? 1.0 - height.r : height.r;

	return sink * height.a;
}

// The walk. Called outside any "if", because it asks how things change across the screen (dFdx, dFdy), which a shader can't ask inside one.
// To leave a polygon out, give it a zero tangent: it gets back the same place and position.
ReliefHit ReliefMarch(vec2 place, vec3 viewPosition, vec3 normal, vec4 tangent)
{
	ReliefHit hit;

	hit.place        = place;
	hit.viewPosition = viewPosition;
	hit.dx           = dFdx(place);
	hit.dy           = dFdy(place);

	// Asked here, because these can't be asked for inside an "if": how far one pixel of the screen moves in the world
	vec3  worldAcross = dFdx(viewPosition);
	vec3  worldDown   = dFdy(viewPosition);
	float viewSize    = dot(viewPosition, viewPosition);

	vec3 straightOut, alongU, alongV;
	bool hasDirections = PictureDirections(normal, tangent, straightOut, alongU, alongV);

	if (ReliefSettings.x <= 0.0 || !hasDirections || viewSize <= 0.0)
	{
		return hit;
	}

	vec3  view   = viewPosition / sqrt(viewSize);    // the line of sight, going away from the eye
	vec3  uSeen  = ReliefToCamera(alongU);
	vec3  vSeen  = ReliefToCamera(alongV);
	float inward = -dot(view, ReliefToCamera(straightOut));

	// Looking at the back of a polygon, or exactly along it
	if (inward <= 0.0)
	{
		return hit;
	}

	// HOW THE PICTURE LIES ON THE WALL: two equations in two unknowns, and wallArea is what they both get divided by
	vec2  wallAcross = vec2(dot(worldAcross, uSeen), dot(worldAcross, vSeen));
	vec2  wallDown   = vec2(dot(worldDown, uSeen), dot(worldDown, vSeen));
	float wallArea   = wallAcross.x * wallDown.y - wallAcross.y * wallDown.x;

	if (abs(wallArea) <= 0.000001)
	{
		return hit;
	}

	vec2 picturePerU = (hit.dx * wallDown.y - hit.dy * wallAcross.y) / wallArea;
	vec2 picturePerV = (hit.dy * wallAcross.x - hit.dx * wallDown.x) / wallArea;

	// How much of the picture one unit of wall takes up; its upside down is how much wall one whole picture covers
	float pictureArea = abs(picturePerU.x * picturePerV.y - picturePerU.y * picturePerV.x);

	if (pictureArea <= 0.0)
	{
		return hit;
	}

	float worldDepth = ReliefSettings.x / sqrt(pictureArea);    // how deep the very deepest is, in the world
	float slant      = max(inward, kReliefLeastSlant);

	// How far along the picture the line of sight goes on its way down to the very deepest
	vec2  wholeWay  = (picturePerU * dot(view, uSeen) + picturePerV * dot(view, vSeen)) * worldDepth / slant;
	float wayLength = length(wholeWay);

	if (wayLength > kReliefMostShift)
	{
		wholeWay = wholeWay * kReliefMostShift / wayLength;
	}

	float above = 0.0;    // the last place on the line still above the surface: 0 is at the polygon, and 1 is at the very deepest
	float below = 0.0;    // the first found to be under it

	// The surface can be right at the polygon here, and then there's nothing to find
	if (ReliefSink(place, hit.dx, hit.dy) > 0.0)
	{
		// The line reaches 1 on the last step, and nothing can be deeper than 1, so this always finds it
		for (int stepNumber = 0; stepNumber < kReliefEvenSteps; stepNumber++)
		{
			below += 1.0 / float(kReliefEvenSteps);

			if (below >= ReliefSink(place + wholeWay * below, hit.dx, hit.dy))
			{
				break;
			}

			above = below;
		}

		// The spot is somewhere between those two. Each halving looks in the middle, and keeps the half it's in.
		for (int halving = 0; halving < kReliefHalvings; halving++)
		{
			float middle = (above + below) * 0.5;

			if (middle >= ReliefSink(place + wholeWay * middle, hit.dx, hit.dy))
			{
				below = middle;
			}
			else
			{
				above = middle;
			}
		}
	}

	hit.place = place + wholeWay * below;

	// The same spot in the world. Going down that far takes this much distance along the line of sight.
	float deeper = min(below * worldDepth / slant, kReliefMostDeeper);

	hit.viewPosition = viewPosition + view * deeper;

	return hit;
}
