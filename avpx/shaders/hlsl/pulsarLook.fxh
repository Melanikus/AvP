// pulsarLook.fxh: A STAR SYSTEM'S PULSAR'S OWN LOOK, at one place on its disc or round it: its disc, darker toward its edge, and its
// glow; its two turning beams; and on a small ball the cells on its face. lightSkyPulsar.psh draws it on the sky, and the level editor's
// Sky Map (a little model of the star system) draws it on the ball it puts at the pulsar's place (editorPulsarBall.psh), so the pulsar
// looks the same in both. Nothing here comes from a file: the registers are the game's own numbers, and every division is held off 0.
//
// It reads the body's registers, declared before it is included (lightSkyPulsar.psh's list, or skyBody.fxh's): c1 the way to the star and
// its radius on the card, c2 across its face and how bright it is drawn, c3 up its face, c6 its colour, and c7.xyz the way one of its
// beams points, as the camera sees it. Its beams' size is given to PulsarLook (below): on the sky, c4.w. Its star numbers (kStarEdge, kGlowReach, kGlowBright) are skyBodyLook.fxh's
// too, so a shader includes one of the two, never both.

// A PULSAR'S TWO BEAMS, for a star that throws them (avpx/game/weather-water/sun_light.cpp, THE PULSAR, and
// THE BLACK HOLE AND PULSAR PAIR): sunPass.fxh's A PULSAR'S JETS, its numbers copied. For such a star, BodyAxis.xyz is the way one beam
// points, as the camera sees it, and beams (PulsarLook's, below; on the sky SkyUp.w) how big they are drawn (0: none). Two thin streaks
// out of the star, opposite each other
static const float kJetLength = 0.6f;     // how far a beam reaches along its line, in lengths of the look (times beams, and times how side-on the beam is to the eye)
static const float kJetThin   = 0.003f;   // how wide a beam is at the star, in lengths of the look (times beams)
static const float kJetWidens = 0.03f;    // how much wider it gets for each unit of look along it
static const float kJetBright = 1.5f;     // how bright a beam is at the star, times the star's colour

// A STAR'S EDGE IS DARKER THAN ITS MIDDLE, as our sun's is (limb darkening): at its very edge it gives 1 - kStarEdge of its middle's light.
// Real: about 0.6 for a star like ours, in the light the eye sees. And round it a glow out to kGlowReach times its radius, kGlowBright of
// its light at the edge, as an eye or a camera sees a bright light. Picked
static const float kStarEdge   = 0.6f;    // how much darker the disc's edge is than its middle (a share of the middle's light)
static const float kGlowReach  = 3.0f;    // how far the glow reaches, in times the star's radius
static const float kGlowBright = 0.35f;   // how bright the glow is at the star's edge, a share of the edge's light

// A STAR TOO SMALL TO SEE IS A SMALL BALL (asked for 2026-12-08, of the black hole's pulsar: "increast the pulsar to make the star visible as
// a little ball, right now I see a too bright line"). A pulsar is about 20 km across: from a planet, a point thousands of times smaller than a
// pixel, so only its beams showed, a line. On the picture where it is drawn on its own (lightSkyPulsar.psh, THE SMOOTH LENS), its disc is
// drawn no smaller than OwnPicture.y pixels in radius, 6 at 1280 by 720: OVERSIZED, and said so, as a camera's glare makes a bright point
// A STAR TOO SMALL TO SEE IS A SMALL BALL. A pulsar is about 20 km across: from a planet, a point thousands of times smaller than a
// pixel, so only its beams would show, as a line. On the picture where it is drawn on its own (lightSkyPulsar.psh, THE SMOOTH LENS), its
// disc is drawn no smaller than OwnPicture.y pixels in radius, 6 at 1280 by 720: OVERSIZED, and said so, as a camera's glare makes a bright
// point look larger than it is. Its edge is then a pixel soft (kEdgeSoft of 6 pixels would be a fifth of one, a stair-stepped edge). The
// ball has the look of lightSun.psh's star (THE CELLS ON A STAR'S FACE): darker toward its edge, with a fine noise on its face that changes
// a few pixels' colour, kBallCellsDeep of its light from the brightest spot to the darkest. Here the noise is fixed to the face and turns
// with the beams, as the star turns. kBallCells is how many cells from its middle to its edge. The noise's numbers are picked
static const float kBallCells     = 4.0f;    // cells of noise from the ball's middle to its edge
static const float kBallCellsDeep = 0.25f;   // how much light the noise takes from the brightest cell to the darkest, a share of the ball's light

// BallNoise: the noise at a place (any two numbers; gives 0 to 1): its square's four corners' numbers, blended on a smooth curve (as smoothstep's). Each corner's number, 0 to 1 with
// no pattern the eye finds, is lightSun.psh's MadeRandom sums on a picked mix of the corner's two whole numbers; the four are worked out at
// once, on the card's four numbers at a time, and with no sin, which costs the card many steps
float BallNoise(float2 place)
{
    float2 corner  = floor(place);
    float2 inside  = place - corner;
    float2 eased   = inside * inside * (3.0f - 2.0f * inside);
    float4 mixed   = (corner.x + float4(0.0f, 1.0f, 0.0f, 1.0f)) * 0.1031f + (corner.y + float4(0.0f, 0.0f, 1.0f, 1.0f)) * 0.3713f;
    float4 once    = frac(mixed * (mixed * 53.17f + 13.71f));
    float4 numbers = frac((once + mixed) * (once * 71.13f + 31.7f));

    return lerp(lerp(numbers.x, numbers.y, eased.x), lerp(numbers.z, numbers.w, eased.x), eased.y);
}

// THE PULSAR'S LOOK at one place. ray: the way the pixel looks, one unit long; toward: how near the star's own way that is. onDisc: where
// that look meets its disc, across and up, in times its radius; fromMiddle: how far that is from the middle. inside: 1 inside the disc, 0
// outside, soft over its edge. toEye: how far toward the eye that spot of the ball is, 1 in the middle and 0 at the rim. ball: 1 to draw
// the cells on a small ball's face (A STAR TOO SMALL TO SEE IS A SMALL BALL, above), 0 for none. beams: their size, as long and as thin in
// proportion (A PULSAR'S TWO BEAMS, above), 0 for none. Gives the light: the disc, the glow round it and the beams, which only add
float3 PulsarLook(float3 ray, float toward, float2 onDisc, float fromMiddle, float inside, float toEye, float ball, float beams)
{
    // A STAR: its disc, darker toward its edge, and its glow round it, which only adds
    float edge = 1.0f - kStarEdge * (1.0f - toEye);
    float past = saturate((fromMiddle - 1.0f) / (kGlowReach - 1.0f));
    float glow = kGlowBright * (1.0f - past) * (1.0f - past);

    // a pulsar's two beams (above): how far this pixel is along their line on the sky from the star, and how far off it
    float3 jetOnSky = BodyAxis.xyz - BodyWay.xyz * dot(BodyAxis.xyz, BodyWay.xyz);
    float  jetShows = length(jetOnSky);
    float3 fromStar = ray - BodyWay.xyz * toward;
    float  along    = dot(fromStar, jetOnSky / max(jetShows, 0.0001f));
    float  offJet   = length(fromStar - jetOnSky / max(jetShows, 0.0001f) * along);
    // beams: on the sky (SkyUp.w) its beams' size to its distance, 1 at its calibration (sun_light.cpp, THE PULSAR'S BEAMS TO ITS DISTANCE;
    // THE PAIR TWICE AS FAR, HALF AS BIG): as long and as thin at the star, in proportion; 0 for no beams
    // never under a millionth (modified 2026-12-11 for the AvP port): with no beams a beam is 0 wide at the star's middle, and the beam's
    // light below would be 0 over 0 there: not a number in IEEE numbers, as some cards make it (pulsar_look_test)
    // beams: on the sky (SkyUp.w) its beams' size to its distance, 1 at its calibration (avpx/game/weather-water/sun_light.cpp, THE PULSAR'S
    // BEAMS TO ITS DISTANCE; THE PAIR TWICE AS FAR, HALF AS BIG): as long and as thin at the star, in proportion; 0 for no beams.
    // The beam's width is never under a millionth: with no beams a beam is 0 wide at the star's middle, and the beam's light below would be
    // 0 over 0 there: not a number in IEEE numbers, as some cards make it (tests/pulsar_look_test.cpp)
    float  jetWide  = max(kJetThin * beams + kJetWidens * abs(along), 0.000001f);
    float  jets     = step(0.0001f, beams) * kJetBright * exp(-(offJet * offJet) / (jetWide * jetWide)) * exp(-abs(along) / (kJetLength * beams * jetShows + 0.0001f));

    // a small ball's face (A STAR TOO SMALL TO SEE IS A SMALL BALL, above): the noise on the disc, turned so its "up" is the way the
    // beams point on the sky (straight right while a beam points at the eye), 1 on average; 1 on every other drawing
    float2 beamOnDisc = float2(dot(jetOnSky, BodyAcross.xyz), -dot(jetOnSky, BodyUp.xyz));
    float2 turnTo     = (dot(beamOnDisc, beamOnDisc) > 0.000001f) ? normalize(beamOnDisc) : float2(1.0f, 0.0f);
    float2 onFace     = float2(turnTo.y * onDisc.x - turnTo.x * onDisc.y, dot(onDisc, turnTo)) * kBallCells;
    float  cells      = 1.0f + ball * kBallCellsDeep * (BallNoise(onFace + 17.37f) - 0.5f);

    return BodyColour.rgb * BodyAcross.w * (inside * edge * cells + (1.0f - inside) * glow + jets);
}
