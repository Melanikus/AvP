// waterFaces.fxh: THE WATER ON A FACE, for the water surface's shaders. Written 2026-12-24 for the AvP port (the one water surface: the risers, the walls
// under a brink and the falls are faces of the same mesh as the floors' water).
//
// These are the sums of avpx/game/weather-water/water_film.h, line for line; that file says what they are and why (the film is the step's own friction law
// solved for the depth; the throw is water leaving a free brink at its own wave's speed). They are called from a VERTEX shader, which has no instruction
// that picks one of two numbers: every "this or that" is both sides worked out and mixed by 0 or 1. So no line here has a side that can divide by nothing
// or take the log of nothing: every divisor and every power's base is held to a least first, and a flow and a fall are held to a most.
// tests/water_faces_shader_test.cpp compiles these by the game's own compiler and runs the code it made against water_film.h's sums.
//
// A FLOW THAT IS NO NUMBER (a none): a vertex shader cannot refuse one by a pick, and NO SUM HERE STOPS ONE. The flow is held between nothing and a most
// before any sum, which stops a flow that is too large or endless; but on a card where a none goes through min and max as it goes through every other sum,
// a none that comes in comes out (the test runs the game compiler's code both ways and says so: 0 on the plain reading, a none on the harder one). What
// keeps a none out is at the two ends: the flow is read from the step's own picture, whose every number the step holds as it writes it (snowCard.fxh
// Clean), and the shader that calls these tests the corner's finished place and takes a real branch on it (waterSurface.vsh, its last lines).

static const float kFilmGravity = 9810.0f;       // mm a second a second (water_step.h kAvPxStepGravity)
static const float kFilmLeastSlope = 0.05f;      // (water_film.h kAvPxFilmLeastSlope)
static const float kFilmLeastFlow = 0.000001f;   // mm2 a second (kAvPxFilmLeastFlow)
static const float kFilmMostFlow = 1.0e9f;       // mm2 a second (kAvPxFilmMostFlow)
static const float kFilmMostFall = 1.0e6f;       // mm (kAvPxFilmMostFall)
static const float kFilmClingsMm = 10.0f;        // (a chosen number, a named guess; kAvPxFilmClingsMm)
static const float kFilmSpringsMm = 30.0f;       // (a chosen number, a named guess; kAvPxFilmSpringsMm)

// A flow and a fall as the sums take them: from nothing to the most
float WaterFilmFlow(float flow)
{
    return clamp(flow, 0.0f, kFilmMostFlow);
}

float WaterFilmFall(float fall)
{
    return clamp(fall, 0.0f, kFilmMostFall);
}

// 1 when there is a flow to speak of, else 0
float WaterFilmIsThere(float flow)
{
    return WaterFilmFlow(flow) > kFilmLeastFlow ? 1.0f : 0.0f;
}

// WHAT GOES OVER A BRINK, mm2 a second for each mm of its length: the brink's place's four sends (mm of depth a step toward +x, -x, +z, -z:
// snowCardFlux.psh), those of the sides the face's way out looks toward, turned from a cell's depth a step into a flow
float WaterBrinkFlow(float4 sends, float2 wayOut, float cellMm, float stepSeconds)
{
    float2 way = wayOut / max(length(wayOut), 0.0001f);
    float4 sides = float4(max(way.x, 0.0f), max(-way.x, 0.0f), max(way.y, 0.0f), max(-way.y, 0.0f));

    return dot(max(sends, 0.0f), sides) * max(cellMm, 0.0f) / max(stepSeconds, 0.000001f);
}

// THE FILM'S THICKNESS, mm
float WaterFilmThick(float flow, float slope, float roughness, float speedCap)
{
    float held = max(WaterFilmFlow(flow), kFilmLeastFlow);
    float s = clamp(slope, kFilmLeastSlope, 1.0f);
    float byFriction = pow(held * max(roughness, 0.001f) / (10.0f * sqrt(s)), 0.6f);
    float byCeiling = held / max(speedCap, 1.0f);

    return max(byFriction, byCeiling) * WaterFilmIsThere(flow);
}

// THE FILM'S SPEED, mm a second
float WaterFilmSpeed(float flow, float slope, float roughness, float speedCap)
{
    float held = max(WaterFilmFlow(flow), kFilmLeastFlow);
    float s = clamp(slope, kFilmLeastSlope, 1.0f);
    float byFriction = pow(held * max(roughness, 0.001f) / (10.0f * sqrt(s)), 0.6f);
    float byCeiling = held / max(speedCap, 1.0f);

    return held / max(byFriction, byCeiling) * WaterFilmIsThere(flow);
}

// THE SPEED WATER LEAVES A FREE BRINK AT, mm a second, and THE DEPTH IT HAS THERE, mm
float WaterBrinkSpeed(float flow)
{
    return pow(max(WaterFilmFlow(flow) * kFilmGravity, 0.000000000001f), 1.0f / 3.0f) * WaterFilmIsThere(flow);
}

float WaterBrinkDepth(float flow)
{
    float speed = WaterBrinkSpeed(flow);

    return speed * speed / kFilmGravity;
}

// HOW FAR OUT thrown water stands after falling `fall`, mm; and HOW THICK it is there
float WaterThrowOut(float flow, float fall)
{
    return WaterBrinkSpeed(flow) * sqrt(2.0f * WaterFilmFall(fall) / kFilmGravity);
}

float WaterThrowThick(float flow, float fall, float speedCap)
{
    float leaves = WaterBrinkSpeed(flow);
    float speed = sqrt(leaves * leaves + 2.0f * kFilmGravity * WaterFilmFall(fall));

    return WaterFilmFlow(flow) / max(min(speed, max(speedCap, 1.0f)), 1.0f) * WaterFilmIsThere(flow);
}

// HOW MUCH OF IT SPRINGS FREE, 0 (it clings to its wall) to 1; hasWall 0 for a brink with no wall under it
float WaterSprings(float flow, float hasWall)
{
    return 1.0f - saturate(hasWall) * (1.0f - smoothstep(kFilmClingsMm, kFilmSpringsMm, WaterBrinkDepth(flow)));
}

// WHERE A FACE'S CORNER STANDS OUT FROM ITS REST PLACE, mm along the face's way out; fall: how far it lies below its brink (0 on the brink)
float WaterFaceStandsOut(float flow, float fall, float slope, float hasWall, float roughness, float speedCap)
{
    float film = WaterFilmThick(flow, slope, roughness, speedCap);

    return film + WaterSprings(flow, hasWall) * max(WaterThrowOut(flow, fall) - film, 0.0f);
}

// HOW THICK THE WATER IS AT A FACE'S CORNER, mm
float WaterFaceThickAt(float flow, float fall, float slope, float hasWall, float roughness, float speedCap)
{
    float film = WaterFilmThick(flow, slope, roughness, speedCap);

    return film + WaterSprings(flow, hasWall) * (WaterThrowThick(flow, fall, speedCap) - film);
}
