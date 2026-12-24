// Modified 2026-11-07 by Melanikus for the AvP port: another marine's lamp can be aimed its own way, by the 1 in LampAim.w.
// Modified 2026-11-14 by Melanikus (Dietrich) for the AvP port: the lamp's strength, half-distance, cone and spill come from the game, in
// LampCone and LampFall, so the console can change them playing alone (R-LAMP-1, avpx/game/player/shoulder_lamp.h, THE LAMP'S LOOK).
// What the light shaders of the screen passes share: the pictures they read (depth, normals, colours), where a pixel is, and how much
// light one light gives a spot (LightShape). Seventeen files take it in, sunPass.fxh among them: lightTotal.psh, lightShare.psh, lightOne.psh, lightOneEcho.psh,
// lightOneEchoWaves.psh, lightWater.psh, lightLampShine.psh, lightLensBody.psh, lightSkyAurora.psh, lightSkyBody.psh, lightSkyEclipse.psh,
// lightSkyHoleBody.psh, lightSkyPulsar.psh, editorBall.psh, editorHoleBall.psh, editorPulsarBall.psh and sunPass.fxh. Each light has to be
// worked out in exactly the same way everywhere, because lightShare and lightOne divide one light by the total that lightTotal added up.
// So the sums live here, once. Nothing here is read from a file: the pictures and registers are the game's own, set before each pass.

sampler2D Depth   : register(s0);    // how far away each pixel is
sampler2D Normals : register(s1);    // which way each pixel faces, as colours from 0 to 1
sampler2D Colours : register(s2);    // each pixel's texture colour. An alpha of 1 means a surface is here, and 0 means nothing is

// x y: one pixel, as a distance on a picture. z w: how far sideways and upwards the view widens with each unit of distance
float4 Screen : register(c0);
// Added 2026-12-08 for the AvP port (the level editor's ground inset; pixel_lights.cpp SetScreenConstant). A view drawn into a box after the main one
// gets Screen's numbers made for rays across ITS box, as if the box sat in the middle of a stand-in picture W + 2L wide (and H + 2T tall), so a
// look turned back into a place (PlacesOfLook) lands on that stand-in picture, not the true one. .xy turns a place on the stand-in picture into
// the true picture's (W + 2L over the window's width, and down the same); .zw is the box's half-size as a look counts it (W over W + 2L, and down).
// Every other drawing, the game's own among them, has 1, 1, 1, 1, and the sums below are then exactly as they were.
float4 ViewOnPicture : register(c200);

// The shapes a light's brightness can take on its way out from the light.
static const float kShapeBaked = 0.0f;    // the game's bake: a cosine fade, and only on surfaces facing the light
static const float kShapeGame  = 1.0f;    // the game's live lights (kshape.cpp, VertexIntensity_Standard_Opt): a straight fade
static const float kShapeFlare = 2.0f;    // the look chosen for flares: strong for most of its reach, then falling away
static const float kShapeCone  = 3.0f;    // the marine's shoulder lamp: a cone that aims at the middle of the screen

// ---- HOW THE WET GLINT LOOKS (a specular highlight). The game reads this file as it starts, so changing one of these needs no rebuild, only a restart. Nobody has judged these yet.

// How strong the glint is. At 1 the very middle of it adds as much as the light gives the surface it's on.
static const float kShineStrength = 0.8f;

// How tight it is. A higher number is a smaller, harder glint, like wet skin, and a lower one is a wide sheen.
static const float kShininess = 40.0f;

// ---- HOW THE MARINE'S SHOULDER LAMP LOOKS. Where the lamp sits and its colour are in avpx/game/player/shoulder_lamp.h, and so are the numbers in LampCone and LampFall below.

// How far ahead of his eyes the lamp is aimed, in millimetres. The lamp is off to the side, so it's angled in to meet the middle of the screen at this distance.
static const float kLampAimsAt = 6000.0f;

// A real small lamp also throws a faint wide spill around its beam. This is how far that reaches, as the cosine of the angle from the cone's middle: 0.77 is 40 degrees.
// It has to be kShoulderLampSpillEdge in avpx/game/player/shoulder_lamp.h, whose limits keep the cone's inside well above it.
static const float kLampSpillOutside = 0.77f;

// How much of the lamp's range it keeps all its light for, before fading out to nothing at the range's end (LAMPRANGE).
static const float kLampReachFadesFrom = 0.75f;

// The lamp's look, from the game: see ShoulderLamp_LightNumbers in avpx/game/player/shoulder_lamp.h, which keeps every number inside its limits. Each has a console command, playing alone.
// LampCone: .x the cone's inside and .y its outside, as cosines of the angle from its middle (strongest inside the first, nothing outside the second, a soft fall between;
// smaller numbers are wider: 0.90 is 26 degrees and 0.86 is 31); .z how strong the spill is where the beam is 1 (0 is none); .w how strong the lamp is (at 1 a wall right
// in front of it shows its own colour).
// LampFall: .x one over the half-distance squared. The half-distance is how far away, in millimetres, its light has fallen to half: a big part of what makes it look like
// light in a room, rather than a shape on the screen, as a near wall is bright and a far one dim.
float4 LampCone : register(c26);
float4 LampFall : register(c27);

// The lamp's aim. For the player's own lamp, .w is 0, and .xy is how far its aim is from where he's looking, across and down, for each unit ahead: it's on a little robot arm
// that follows him (see ShoulderLamp_FollowTheView in avpx/game/player/shoulder_lamp.h). For any other marine's lamp, .w is 1, and .xyz is the way it points, in the same numbers as the light list.
float4 LampAim : register(c25);


// Where on a picture this pixel is. Half a pixel on, because a picture's pixels are read at their middles.
float4 PlaceOnPicture(float2 screenPlace)
{
    return float4((screenPlace + 0.5f) * Screen.xy, 0.0f, 0.0f);
}

// Where this pixel is, in the same space as the light list. The picture only says how far away it is, but where it falls on the screen gives
// the rest, because the view widens evenly with distance. No half pixel here: Direct3D 9 puts a pixel's middle exactly on its number.
float3 PositionHere(float2 screenPlace, float distance)
{
    float across = (screenPlace.x * Screen.x * 2.0f - 1.0f) * Screen.z;
    float up     = (1.0f - screenPlace.y * Screen.y * 2.0f) * Screen.w;

    return float3(across * distance, up * distance, distance);
}

// Which way this pixel faces. A shape can really have a zero normal, which the picture holds as a grey close to 0.5, not exactly. Anything
// that short was a zero, so it's made one. A zero then lights as the game lights it: as a surface turned side-on.
float3 NormalHere(float4 place)
{
    float3 normal = tex2Dlod(Normals, place).xyz * 2.0f - 1.0f;

    return (dot(normal, normal) < 0.25f) ? float3(0.0f, 0.0f, 0.0f) : normal;
}

// The glint of one light on this spot, from 0 to 1: it's strongest where the surface is turned halfway between the light and the eye, so it slides over the surface as either moves. The bumps come from the normal,
// which the relief picture has already tilted in the surface pass. The eye is at 0 0 0, because that's where the space of the light list and of PositionHere starts. This isn't in LightShape, and it mustn't be:
// lightTotal adds that up, and the others divide by it, so a glint in there would change how much of a pixel's light each shadow takes.
float ShineHere(float3 toLight, float3 position, float3 normal)
{
    // A direction with no length would divide by 0, and that pixel could come out any colour. It happens with a light exactly on the spot, or straight behind a surface, so the sizes here are never taken as less than a small number.
    float3 toLightNow = toLight / max(length(toLight), 1.0f);

    if (dot(normal, toLightNow) <= 0.0f)
    {
        return 0.0f;
    }

    float3 halfway = toLightNow - position / max(length(position), 1.0f);

    // Not below a very small number, because some cards can't raise exactly 0 to a power
    return pow(max(dot(normal, halfway / max(length(halfway), 0.0001f)), 0.0001f), kShininess);
}

// How much light one light gives this spot, before its brightness. light is x y z and one over its range.
// LightShape: gives a number from 0 up. shape is one of the kShape numbers above (the tests between them are at 0.5, 1.5 and 2.5); position and normal are PositionHere's and
// NormalHere's for this pixel. A zero normal is lit as a surface turned side-on. Every division is held off 0 by a max or by adding 1; the
// two numbers it takes on trust are light's one over the range and the lamp's LampFall.x, which the game holds inside their limits
// before it sends them (this file does not).
float LightShape(float4 light, float shape, float3 position, float3 normal)
{
    float3 toLight = light.xyz - position;
    float  howFar  = length(toLight);
    float  reach   = saturate(howFar * light.w);
    float  turned  = dot(normal, toLight / max(howFar, 1.0f));
    float  slant   = (turned + 0.25f) * 0.5f;

    // PAST THE EDGE. A polygon's stored normals can lean, because a corner's normal is shared with the polygons that meet there. With a lamp hanging just under a flat
    // ceiling, the true angle is so small that the lean outweighs it, and part of the ceiling looks turned away when it isn't. So "turned" can't say whether a surface
    // really faces a light. The surface itself can: its true flat direction comes from how the distance changes from this pixel to the next. A lamp on the same side of
    // that flat surface as the eye can reach it, and past the edge the surface gets an eighth, which is what the game gives (VertexIntensity_Standard_Opt in kshape.cpp),
    // so there's no step where "turned" crosses zero. A lamp on the far side gets nothing, as before: that's the back of a wall, and its shadow doesn't cover it. The change
    // from one to the other takes a quarter of a degree each way, so a lamp lying in the surface's own plane doesn't flip with the smallest rounding.
    float3 flat        = cross(ddx(position), ddy(position));
    float  eyesSide    = (dot(flat, position) > 0.0f) ? -1.0f : 1.0f;
    float  lampsSide   = eyesSide * dot(flat, toLight) / max(length(flat) * howFar, 0.0001f);
    float  pastTheEdge = 0.125f * saturate(0.5f + lampsSide * 114.0f);

    if (shape < 0.5f)
    {
        return cos(1.5707963f * reach) * saturate(turned);
    }

    if (shape < 1.5f)
    {
        // The game gives a point turned away from a live light an eighth of that light anyway. Here that's for a surface with no direction of its own, which NormalHere
        // makes exactly zero, and for one whose true flat surface faces the light. See PAST THE EDGE above.
        return (1.0f - reach) * ((turned > 0.0f) ? slant : (turned == 0.0f) ? 0.125f : pastTheEdge);
    }

    if (shape > 2.5f)
    {
        // The middle of the cone goes from the lamp to the place it's aimed at, and this says how close to that this spot is. A surface with no direction of its own gets the same eighth as above.
        float along = dot(normalize(lerp(float3(LampAim.x * kLampAimsAt, -LampAim.y * kLampAimsAt, kLampAimsAt) - light.xyz, LampAim.xyz, LampAim.w)), -toLight / max(howFar, 1.0f));
        float inCone = smoothstep(kLampSpillOutside, LampCone.x, along) * LampCone.z + smoothstep(LampCone.y, LampCone.x, along);
        float facing = (turned == 0.0f) ? 0.125f : saturate(turned);

        // THE LAMP'S EDGE OF REACH (modified 2026-12-21 for the AvP port; asked for the same day: "its range could maybe be doubled"). It fades out only over the last
        // part of its range, kLampReachFadesFrom on: inside that the half-distance (LampFall) alone shapes the light, and the range (LAMPRANGE) is where it ends. It was
        // (1 - reach squared) over the whole range, which dimmed it everywhere, so a longer half-distance only made it brighter, never reach further.
        // THE LAMP'S EDGE OF REACH: the lamp fades out only over the last part of its range, kLampReachFadesFrom on: inside that the half-distance
        // (LampFall) alone shapes the light, and the range (LAMPRANGE) is where it ends. (A fade of 1 - reach squared over the whole range would dim
        // it everywhere, so a longer half-distance would only make it brighter, never reach further.)
        float edgeOfReach = 1.0f - smoothstep(kLampReachFadesFrom, 1.0f, reach);

        return LampCone.w * inCone * facing * edgeOfReach / (1.0f + howFar * howFar * LampFall.x);
    }

    return (1.0f - reach * reach) * ((turned > 0.0f) ? slant : pastTheEdge);
}

// A LOOK TURNED BACK INTO A PLACE (PositionHere the other way round, as lightBend.fxh, lightLensBody.psh and lightSkyEclipse.psh find one).
// onView: the look across the view, -1 to 1 (its x and y over its z, over Screen's .zw). Gives back .xy, where to read the screen's pictures (0 to 1
// over the true picture, with the half pixel a picture's pixel is read at), and .zw, the place on the view's own box (0 to 1 across it), which says
// whether the look is on the view at all: in the game the whole screen, both the same; in a box drawn after the main view, the box alone, so a
// read never lands on the main view drawn round it
float4 PlacesOfLook(float2 onView)
{
    float2 onBox        = onView / max(ViewOnPicture.zw, 0.001f);
    float2 boxPlace     = float2(0.5f + 0.5f * onBox.x, 0.5f - 0.5f * onBox.y) + 0.5f * Screen.xy;
    float2 picturePlace = (float2(0.5f + 0.5f * onView.x, 0.5f - 0.5f * onView.y) + 0.5f * Screen.xy) * ViewOnPicture.xy;

    return float4(picturePlace, boxPlace);
}
