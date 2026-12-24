// skyBody.fxh: WHAT A STAR SYSTEM'S BODY'S TWO PASSES SHARE (THE ECLIPSE'S LOOK AS ONE PASS). lightSkyBody.psh draws each body
// on the sky; lightSkyEclipse.psh draws the eclipse's look straight after the own pass of each body on the sun's disc (the covering-most
// one with the whole look; avpx/renderer/direct3d9/pixel_lights.cpp, PixelLights_AddSkyBodies). Both read the same numbers for that body and find where each
// pixel is for it the same way, here, so the two can never disagree about where the body or the sun is.
//
// HOW A PIXEL FINDS ITS PLACE ON THE BODY (the planets proof's way). Think of a flat card held square to the way to the body, one unit from
// the eye. The pixel's look meets that card somewhere; how far that is from the card's middle, across and up, in times the body's radius
// on the card, is where it is on the body's disc: 0 in the middle, 1 at the edge.

// THE REGISTERS FOR ONE BODY (avpx/game/weather-water/sun_light.cpp DrawTheSystemsBodies, kSkyBodyNumbers): c1 to c7, and c17 and c18, the sun's disc behind
// it. lightSkyBody.psh lists every register of its pass; lightSkyEclipse.psh lists its own
float4 BodyWay    : register(c1);   // .xyz: the way TO the body, one unit long, as the camera sees it. .w: its radius on the card (the tangent of half its width on the sky)
float4 BodyAcross : register(c2);   // .xyz: the way across its face, level with the ground. .w: how bright it is drawn, 1 as its colour
float4 BodyUp     : register(c3);   // .xyz: the way up its face. .w: 1 for a star, 0 for a planet or a moon
float4 SkyUp      : register(c4);   // .xyz: which way is up, as the camera sees it. .w: 1 for a gas giant's bands, 0 for none
float4 BodyLight  : register(c5);   // .xyz: the way to the star that lights it, on its face: across, up, and toward the eye, one unit long. .w: how much light its dark side keeps
                                    // For a star (it has no star lighting it): .xyz is what the air leaves of its light on the map, each colour 0 to 1;
                                    // .w is 1 for the second sun, lit as the sun's rays are with its own shadows (lightSkyBody.psh), else under 1
float4 BodyColour : register(c6);   // .rgb: its colour, 0 to 1 (a planet's already times its star's). .w: how much of the sky's own light lies in front of it, 0 at night to 1 by day
float4 BodyAxis   : register(c7);   // .xyz: the way its spin axis points, on its face: across, up, and toward the eye
                                    // .w, for a STAR: its share of the sun's light on the map (avpx/game/weather-water/second_sun.h), 0 for none. Read only for a star
// A BODY IN FRONT OF THE SUN HIDES ITS DISC BY DAY (below): c17 and c18, past the c16 the smooth lens's proof has
float4 SunDisc    : register(c17);  // .xyz: the way to the sun, as the camera sees it. .w: the cosine of its drawn disc's outer edge; 2 for a body not in front of it
float4 SunDiscIn  : register(c18);  // .x: the cosine of the disc's inner edge, where it is drawn whole; 3 for a body not in front of it

// How soft a body's edge is, as a part of its radius: enough to hide the steps of the pixels, no more
static const float kEdgeSoft = 0.03f;

// HOW FAR ROUND THE SUN THE BODY HIDES IT (2026-12-14, reported of the small ground view: "Therer is still the slightest faint
// circle/halo of the sun behind the planet"). The body hides all of what is behind it out to kHideWhole times the sun's drawn radius, and
// none of it from kHideNone times, smoothly between. Until then it hid it only to the drawn disc's outer edge, over a soft band a few
// pixels wide just past it: on that band the face let a share of the frame through, which there holds the sun's own soft edge and its
// brightest glow, and that drew a thin light ring round the sun on the dark face (measured 0.68 of a step above the face, on the Als-dm level).
// HOW FAR ROUND THE SUN THE BODY HIDES IT. The body hides all of what is behind it out to kHideWhole times the sun's drawn radius, and
// none of it from kHideNone times, smoothly between. (Hiding it only to the drawn disc's outer edge, over a soft band a few pixels wide
// just past it, would let a share of the frame through on that band, which there holds the sun's own soft edge and its brightest glow:
// a thin light ring round the sun on the dark face, measured 0.68 of a step above the face on the Als-dm level.)
// kHideWhole is where lightSkyEclipse.psh reads the sky it puts on the face over the sun (its ring, at 1.25 of the edge), so the face is the
// same colour on both sides of it. Both are kept as squares: past the edge the angles are small, and there one minus the cosine of k times
// an angle is k squared times one minus the angle's cosine, so no angle needs to be worked out. Picked by measure, on the Als-dm level
static const float kHideWhole = 1.5625f;   // 1.25 squared
static const float kHideNone  = 2.25f;     // 1.5 squared

// WHERE A LOOK MEETS THE BODY'S DISC, for a look one unit long whose nearness to the body's own way is toward: across and up, in times its
// radius (the planets proof's way, above). The sky's passes find their look from the surface pictures (FindTheBodyHere, below); the level
// editor's Sky Map finds it from the corners of the ball it draws for the body (editorBall.psh). Both find the place on the body here, so
// the sky and the editor can never disagree about where a body is or how wide
float2 BodyOnDisc(float3 ray, float toward)
{
    // where the look meets the card (never divided by less than a hundredth: a look that far off the body draws nothing anyway)
    float3 onCard = ray / max(toward, 0.01f) - BodyWay.xyz;

    return float2(dot(onCard, BodyAcross.xyz), -dot(onCard, BodyUp.xyz)) / max(BodyWay.w, 0.0001f);
}

// Inside the disc: 1 in it, 0 out of it, soft over its last kEdgeSoft (fromMiddle: how far from its middle, in its radii)
float InsideTheDisc(float fromMiddle)
{
    return 1.0f - smoothstep(1.0f - kEdgeSoft, 1.0f, fromMiddle);
}

// WHERE A PIXEL IS, FOR THE BODY: what both passes need to know about one pixel, found once here
struct BodyHere
{
    float4 place;       // where the pixel is on the screen's pictures (lightShapes.fxh)
    float4 colour;      // the surface pictures' colour there; its alpha under a half where nothing was drawn, the sky
    float3 ray;         // which way the pixel looks, one unit long
    float  toward;      // how near the body's own way that is
    float2 onDisc;      // where the look meets the body's disc, across and up, in times its radius
    float  fromMiddle;  // how far that is from the disc's middle, in its radii
    float  shown;       // 1 where the body is drawn at all: in front of the eye, on a pixel of sky, above the horizon
    float  inside;      // 1 inside the disc, 0 outside, soft over its last kEdgeSoft
    float  hideStar;    // 1 where the body's own drawn disc covers the sun's (a body in front of the sun; 0 for any other)
};

// FindTheBodyHere: finds where one pixel (screenPlace, in pixels) is on the body and whether the body is drawn there. It reads the
// colour picture once (an alpha of half or less means sky, so the body may be drawn there) and divides by nothing it has not held off 0.
BodyHere FindTheBodyHere(float2 screenPlace)
{
    BodyHere here;

    here.place  = PlaceOnPicture(screenPlace);
    here.colour = tex2Dlod(Colours, here.place);

    // which way this pixel looks, and how near the body's own way that is
    here.ray    = normalize(PositionHere(screenPlace, 1.0f));
    here.toward = dot(here.ray, BodyWay.xyz);

    // where the look meets the body's disc (BodyOnDisc, above)
    here.onDisc     = BodyOnDisc(here.ray, here.toward);
    here.fromMiddle = length(here.onDisc);

    // drawn only: in front of the eye, on a pixel of sky (an alpha under a half: nothing was drawn there), above the horizon
    float inFront = step(0.01f, here.toward);
    float onSky   = step(here.colour.a, 0.5f);
    float above   = smoothstep(-0.01f, 0.01f, dot(here.ray, SkyUp.xyz));

    here.shown = inFront * onSky * above;

    // inside the disc: 1 in it, 0 out of it, soft over its edge (InsideTheDisc, above)
    here.inside = InsideTheDisc(here.fromMiddle);

    // ONLY THE BODY'S OWN DRAWN DISC HIDES THE STAR (lightSkyBody.psh): where it is in front of the sun's disc, and round it out to
    // kHideNone times its radius (HOW FAR ROUND THE SUN THE BODY HIDES IT, above). off: one minus the cosine from the sun's middle; edge: the
    // same at the drawn disc's outer edge. A body not in front of the sun has SunDisc.w 2 (no cosine is that): it hides none
    float off       = 1.0f - dot(here.ray, SunDisc.xyz);
    float edge      = 1.0f - SunDisc.w;
    float onSunDisc = (SunDisc.w <= 1.0f) ? 1.0f - smoothstep(kHideWhole * edge, kHideNone * edge, off) : 0.0f;

    here.hideStar = onSunDisc * here.inside;

    return here;
}
