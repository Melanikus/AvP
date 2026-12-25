// HOW THE SUN'S SHADOWS AND THE OPEN SKY ARE READ, for every shader that lights with the sun: the sun's pass
// over the screen (lightSun.psh) and the water lit per pixel (lightWater.psh, in lightWaterSun.psh). One place, so the walls and the water beside
// them always agree. See avpx/game/weather-water/sun_light.h for what the sun's two pictures are. The game reads this file as it starts, so changing one of these
// numbers needs no rebuild, only a restart. They have not been tuned by eye yet.

// ---- HOW THE SUN'S SHADOWS LOOK

// A surface the sun does see must not shadow itself: its own entry in the picture is a texel wide, and on a slanted surface that texel
// covers a little rise. So the place looked up is lifted off the surface by this many texels, along the way the surface faces,
static const float kSunLiftTexels = 1.5f;

// and it may be this many texels farther along its ray than the picture says and still count as lit, more as the surface slants away.
static const float kSunSlackTexels = 1.0f;
// kSunSlackSlantTexels: how many more texels of slack a surface slanted away from the sun gets, at its most slanted.
static const float kSunSlackSlantTexels = 3.0f;

// ---- WHERE THE DAYLIGHT STOPS AT A ROOF'S EDGE

// The sky picture is read at sixteen spots too, but this many texels apart, so the daylight fades over a wide band at a doorway (about
// six texels times this) and doesn't draw a second shadow line there.
static const float kSkySpreadTexels = 2.0f;

// The place looked up is lifted off its surface by this many sky texels, and may be this many texels lower than the picture says and
// still count as open: the spots reach out sideways, and on sloping ground the ones uphill would otherwise count as a roof. It must stay
// well under a room's height: a ceiling closer to the lifted place than this slack would not count as a roof at all.
static const float kSkyLiftTexels  = 1.5f;
// kSkySlackTexels: how many sky texels lower than the picture says a place may be and still count as open.
static const float kSkySlackTexels = 2.0f;

// A WIDER STAR'S SPOTS ON A SLANTED SURFACE (SOFT EDGES, below). The slack above is sized for our sun's
// spots. A wider star's spots reach farther out, and on a surface slanted to the sun a spot far out lies on the surface well nearer to or
// farther from the sun than the place itself: held to the place's own distance, the surface would shadow itself there. So for the reach past
// our sun's, each spot is held to the surface's own distance at that spot, as if the surface were flat there. A surface nearly edge-on to the
// sun would throw that far off, so it is held to this many units along the ray for each unit across it (about 80 degrees from facing the sun:
// picked; such a surface gets almost none of the sun anyway).
static const float kSunMostLean = 6.0f;

// THE SPOTS: where each of the sixteen is, from the place, in steps of the star's width in texels (SOFT EDGES, below).
// Our sun's and a smaller star's: four by four, a step apart, over a square three steps across.
static const float2 kSpotsOfOurSun[16] = {
    float2(-1.5f, -1.5f), float2(-0.5f, -1.5f), float2(0.5f, -1.5f), float2(1.5f, -1.5f),
    float2(-1.5f, -0.5f), float2(-0.5f, -0.5f), float2(0.5f, -0.5f), float2(1.5f, -0.5f),
    float2(-1.5f,  0.5f), float2(-0.5f,  0.5f), float2(0.5f,  0.5f), float2(1.5f,  0.5f),
    float2(-1.5f,  1.5f), float2(-0.5f,  1.5f), float2(0.5f,  1.5f), float2(1.5f,  1.5f) };

// PAST OUR SUN'S WIDTH, EACH SPOT IN A ROW AND A COLUMN OF ITS OWN. Four by four, a whole step apart, an
// edge crosses a row or a column of four spots at once, so a wide star's edge fades in five bands as wide as the star (0, 4, 8, 12 and 16
// spots), and the bands show. So past our sun's width the same sixteen spots sit over the same square, but each in a column and a row of its own
// (sixteen different columns and sixteen different rows) on a grid five times finer: an edge along either side of the picture crosses them one at
// a time (seventeen levels, each band a fifth of a step wide), and at any other angle no two neighbouring spots are more than 0.57 of a step
// apart, measured square to the edge (four by four: a whole step). The same sixteen look-ups, a few more instructions. Searched for by a
// short program among such patterns, for the smallest such gap at its worst angle (every degree tried), then the spots kept apart (the
// nearest two are 0.45 of a step apart): picked, not measured
static const float2 kSpotsPastOurSun[16] = {
    float2(-0.9f, -0.9f), float2(-1.3f, -0.5f), float2(-1.1f,  0.7f), float2(-1.5f,  1.1f),
    float2(-0.1f, -1.1f), float2(-0.3f, -0.7f), float2(-0.7f,  0.3f), float2(-0.5f,  1.3f),
    float2( 0.3f, -1.5f), float2( 0.1f, -0.3f), float2( 0.5f,  0.1f), float2( 0.7f,  1.5f),
    float2( 1.1f, -1.3f), float2( 1.5f, -0.1f), float2( 0.9f,  0.5f), float2( 1.3f,  0.9f) };

// SOFT EDGES: how many of sixteen spots of the sun's shadow picture round this place the sun's ray reaches, 0 to 16 (THE SPOTS, above), each
// reached or not, so a shadow's edge fades over about four texels and doesn't show the picture's squares. position and normal are in the
// light list's space; facing is how squarely the surface faces the sun, 0 to 1. toPicture and picture are the shader's own numbers for the
// shadow picture (sunPass.fxh's ToPicture and Picture: from a place to the picture, and the picture's sizes).
// A STAR'S OWN SIZE. A shadow's edge is as soft as the star is wide in the sky: light from a wide star
// comes in from a wider spread of ways, so its shadows' edges fade over more ground, and a point's edges are sharp. picture.z is the star's
// width in times our sun's (avpx/game/weather-water/sun_light.h HOW BIG A STAR LOOKS; never under kSmallestDisc, 0.15, and never over kWidestShadowEdge, 5, what the
// sixteen spots can carry), and the spots are spread that many texels apart: one for our sun, exactly as before, 3.7 for a red dwarf (an
// edge almost four times as wide), 0.15 for the smallest point (an edge as sharp as the picture's own texels allow). The widths are real;
// that the spots spread as the width is the picked part.
// SunReachedSpots: gives how many of the sixteen spots are reached, 0 to 16 (see above). Takes the shadow picture (shadows), the shader's
// toPicture and picture (sizes the game works out: this file divides by picture.w, picture.x and turn, the last only when it is not 0),
// and the place's position, normal and facing. It reads the shadow picture sixteen times and writes nothing; nothing here comes from a file.
float SunReachedSpots(sampler2D shadows, float4 toPicture[3], float4 picture, float3 position, float3 normal, float facing)
{
    // where this place falls on the sun's picture, lifted a little off its own surface
    float4 lifted = float4(position + normal * (kSunLiftTexels * picture.y), 1.0f);
    float2 onPicture = float2(dot(lifted, toPicture[0]), dot(lifted, toPicture[1]));
    float  along = dot(lifted, toPicture[2]);
    float  slack = (kSunSlackTexels + kSunSlackSlantTexels * (1.0f - facing)) * picture.y / picture.w;
    float  reached = 0.0f;

    // A WIDER STAR'S SPOTS ON A SLANTED SURFACE (above): how much farther along the ray the surface is for each step across the picture, from
    // the way it faces and the picture's three lines (the step on the surface that moves the picture's place by one, and no step off the
    // surface). Held to kSunMostLean; a surface with no direction (a normal of 0) gets none. Only for the reach past our sun's (beyond), so
    // our sun's and a smaller star's spots are held exactly as for our sun
    float3 acrossFaced = cross(toPicture[1].xyz, normal);
    float3 downFaced   = cross(normal, toPicture[0].xyz);
    float  turn        = dot(toPicture[0].xyz, acrossFaced);
    float2 lean        = float2(dot(toPicture[2].xyz, acrossFaced), dot(toPicture[2].xyz, downFaced));
    float  mostLean    = kSunMostLean * abs(turn) * picture.y / (picture.w * picture.x);

    lean *= min(1.0f, mostLean / max(length(lean), 1.0e-30f));

    float2 leanPerSpot = (turn != 0.0f ? lean / turn : float2(0.0f, 0.0f)) * (picture.x * max(picture.z - 1.0f, 0.0f));
    bool   pastOurSun  = picture.z > 1.0f;   // THE SPOTS (above): each in a row and a column of its own

    for (int k = 0; k < 16; k++)
    {
        float2 fromMiddle = pastOurSun ? kSpotsPastOurSun[k] : kSpotsOfOurSun[k];
        float2 spot       = onPicture + fromMiddle * (picture.x * picture.z);

        reached += (tex2Dlod(shadows, float4(spot, 0.0f, 0.0f)).r + slack >= along + dot(fromMiddle, leanPerSpot)) ? 1.0f : 0.0f;
    }

    return reached;
}

// SkyOpenSpots: THE OPEN SKY: the same sixteen spots on the picture taken straight down, spread wider. How many have nothing above this place is how
// much sky it has, 0 to 16: under a roof none. toSky and sky are the shader's own numbers for the sky picture
float SkyOpenSpots(sampler2D skyPicture, float4 toSky[3], float4 sky, float3 position, float3 normal)
{
    float4 liftedForSky = float4(position + normal * (kSkyLiftTexels * sky.y), 1.0f);
    float2 onSky = float2(dot(liftedForSky, toSky[0]), dot(liftedForSky, toSky[1]));
    float  down = dot(liftedForSky, toSky[2]);
    float  skySlack = kSkySlackTexels * sky.y / sky.w;
    float  open = 0.0f;

    for (int skyRow = 0; skyRow < 4; skyRow++)
    {
        for (int skyColumn = 0; skyColumn < 4; skyColumn++)
        {
            float2 spot = onSky + (float2((float)skyColumn, (float)skyRow) - 1.5f) * (kSkySpreadTexels * sky.x);

            open += (tex2Dlod(skyPicture, float4(spot, 0.0f, 0.0f)).r + skySlack >= down) ? 1.0f : 0.0f;
        }
    }

    return open;
}
