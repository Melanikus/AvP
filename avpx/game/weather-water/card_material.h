// card_material.h: THE CARD BUILD-UP'S MATERIAL, SNOW OR WATER: this one table holds BOTH. Written 2026-12-23 for the AvP port (the rain and snow proof of concept).
//
// THE WANT: the water version of the snow's build-up, with fast flowing water in the snow's place. The card's build-up (snow_card_draw.cpp, snowCard*.psh)
// steps a field a cell a texel, and every pass reads it; what makes it SNOW or WATER is a few numbers and one rule, kept here and chosen by one launch word:
//   -dev -rendercardmaterial=water | snow   (snow when not said; with snow every number below is the one the build-up always had, so nothing changes)
// Water needs the card (-rendersnowcard), the cut (-rendersnowcover=cut) and rain (-renderweather=rain); asked without them it is left as snow and the log says why.
// SNOW spreads by how FULL each cell is of what it holds (a smoothing: it never pools or runs downhill). WATER spreads by the SURFACE (ground and its small unevenness
// less the depth): from the higher surface to the lower, so it runs downhill and fills hollows; each pair moves the spread's share of the surface's difference, held to a quarter of what
// the giver has (the same both ways round, so what one gives the other gets: nothing is made or lost, and it is stable up to a spread of 0.25). Faster water is more steps, not a
// bigger share: a step of 1/60 s and up to 16 a frame. A lip's high cell sheds everything past its hold, which for water is none.
// WATER BY THE FLUX ("water"): each cell keeps what it sends toward each of its four neighbours (the FLUX, a picture on the card), by ONE step (water_step.h; snowCardFlux.psh):
// each pair of cells keeps its flow from step to step, gravity pushes it by the water standing at the pair, friction (Manning's, with the roughness below) holds it, a fall
// carries the edge's own flow, and all four sends are scaled so a cell never sends more than it has. Both cells of a pair read the one number, so nothing is made or lost. That
// step crosses a ground difference up to pipeLimit (one 1 m cell at 45 degrees), and a lip is only past it, so each drop has ONE way. The flux is
// read by the ground's pixel shader to tell running water from still, and the colour view counts them apart.
// The drawing takes water's look from the same table (a thin flat film, a pool line that a few mm of water passes, a dark glossy surface).

#ifndef CARD_MATERIAL_H
#define CARD_MATERIAL_H

#include <math.h>   // pow: what a ceiling's back keeps over a step (AvPxCardMaterial_BackKeeps)
#include <string.h>   // strncmp: the most-rows word's reader (AvPxCardMaterial_ReadMostRows)

enum AvPxCardMaterialKind { kAvPxCardMaterialSnow = 0, kAvPxCardMaterialWater = 1 };

inline bool AvPxCardMaterial_IsWater(int kind)
{
	return kind == kAvPxCardMaterialWater;
}

// What the launch word asked (winmain.cpp); the build-up decides at the level's start whether it can be had (AvPxCardWater_On, avpx_weather_buildup.h)
inline int &AvPxCardMaterial_Asked()
{
	static int kind = kAvPxCardMaterialSnow;
	return kind;
}

struct AvPxCardMaterialNumbers
{
	double stepSeconds;   // one step of the card, seconds
	int mostSteps;        // the most steps a frame (a long frame never stalls)
	double spread;        // the share of a difference one pair moves in a step; below 0: the build-up's own (the snow's, from the cell's size)
	double lipHold;       // mm a lip's high cell holds; what is past it falls to the low cell
	double capMm;         // mm a cell holds at most; 0: the build-up's own for each cell (the snow's drifts against a wall). WATER: 10 m (ours): a bound only, so a pool fills a basin to its rim.
	                      // Past about 2 m of water a 32-bit depth no longer takes x1 rain's 0.0002 mm a step, so a deep pool there rises by its inflow alone
	float liftCap;        // mm: the most the drawn film stands over its floor (water; 0: the snow's mounds)
	float poolDepth;      // mm: the depth at which the pool line is fully passed (floodSnowSnow.psh PoolOver: 120 for snow)
	bool flux;            // water with momentum: the flux pictures (below); false: the pair rule
	double movingMms;     // mm a second: water running at least this fast (over 1 mm deep) is MOVING, else still
	double roughness;     // Manning's n for the step's friction (0.013 smooth concrete, 0.03 stone; ours 0.025, -rendercardroughness= for a test); 0 for snow
	double speedCapMms;   // mm a second: no pipe sends faster than this; 0 for snow. 10 m/s since 2026-12-23. It is the CEILING: the friction (roughness, above)
	                      // sets the speed a stream really takes, a metre of water on a 1 in 100 slope about 4 m/s, and only deep water on a steep floor reaches
	                      // the ceiling. WHY THE STEP STAYS SOUND AT IT: a pipe sends at most speed x step / cell of what stands at its edge, 10 m/s x 1/60 s over a
	                      // 1 m cell = a sixth; a cell has four pipes, so at most two thirds leaves in a step even if all four run at the ceiling, and the scaling
	                      // at the flux's end holds the four to what the cell has in any case. The ceiling only LIMITS what the surface's drop would send; raising
	                      // it lets through more of that, never more than it. Past 15 m/s on a 1 m cell at this step (a quarter a pipe) the four could ask for the
	                      // whole cell: kAvPxCardMostSpeedShare below holds the table to that, and the test asks it of the table's own numbers
	double rainMmPerHour; // mm an hour: the water's OWN rain (ours, 50: heavy rain), times the build-up's multiplier as the old line multiplied its 500; 0: the build-up's own full-depth rate (snow)
	double sheenFromMms;  // mm a second: a thin sheet that flows at least this fast (and is 0.1 mm deep, with no pool drawn there) is drawn as a SHEEN in the normal view, and counts as drawn in the colour view (ours, 10); 0: none
	double pipeLimit;     // mm: the most the grounds of two cells may differ for water to pass between them, and a lip is only past it; 0: the build-up's own step (the snow's 300)
	double waveMm;        // mm: the height of the bump a body moving through the water carries (snowCardWaves.psh), in water 200 mm deep or deeper: a bigger number makes a body's
	                      // waves on the water taller (ours, 40: high enough to show on the ground's 25 cm pieces; -rendercardwave= for another); 0 for snow
	double shallowPercent; // percent: how much of its floor the SHALLOWEST water hides (5); it rises evenly to 90% at a metre of water. 0 for snow
	double shakePixels;   // pixels: how far the floor seen THROUGH moving water is moved on the screen by a ripple at its steepest, a metre from the eye, on a screen 1080 lines
	                      // high (floodSnowSnow.psh THE FLOOR SHAKES THROUGH MOVING WATER; ours, 40; -rendercardshake= for another); 0: no shake. 0 for snow
	double mirrorPercent; // percent: how much of the sky's mirror, by the angle it is seen at, is laid OVER the floor seen through the water (floodSnowSnow.psh THE SKY ON TOP;
	                      // ours, 100: all of it; -rendercardmirror= for another); 0: none, and the sky stays in the water's own colour, thinned by its alpha. 0 for snow
};

inline AvPxCardMaterialNumbers AvPxCardMaterial_Numbers(int kind)
{
	if (kind == kAvPxCardMaterialWater)
	{
		return { 1.0 / 60.0, 16, 0.2, 0.0, 10000.0, 40.0f, 8.0f, true, 500.0, 0.025, 10000.0, 50.0, 10.0, 1000.0, 40.0, 5.0, 40.0, 100.0 };   // moving from 500 mm/s: the one constant every reader takes
	}

	return { 1.0 / 30.0, 8, -1.0, 150.0, 0.0, 0.0f, 120.0f, false, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 };   // snow: the steps of 1/30 s, at most 8 a frame, a lip's hold 150 mm (kAvPxSnowLipHold), as before
}

// THE VIEWS OF THE WATER, -dev -rendercardview=flow | speed | motion | chevrons | onpicture (whole words; anything else leaves the normal view and says so):
//   flow:  see below. speed: the colour view's water, its B carrying the water's SPEED (64 + 191 x log2(1 + mm/s) / log2(10001), 0 to 10000 mm/s) instead of its depth, so a run's bins show how
//          much of the sheet runs over the moving line.
//   motion: THE WATER'S MOTION MAP, flat: in the colour view the
//          water is coloured by the card's flux alone, no light, no texture. THE COLOUR, so a tool can count it: STILL water (under the sheen's floor, 10 mm a second, or no flux) is
//          grey, 128 128 128. RUNNING water has a HUE for the way it runs seen from above (the colour wheel: red toward +x, yellow-green a quarter turn on toward +z, cyan toward -x,
//          violet toward -z) and a BRIGHTNESS for its speed on the speed view's own scale (its largest number = 64 + 191 x log2(1 + mm/s) / log2(10001)); the colour is three quarters
//          full, so its smallest number is a quarter of its largest and never 0: the level round it is drawn in red alone. J's WATER MOTION place is this view (d3d_render.cpp).
//   chevrons: THE MOTION MAP WITH AN ARROWHEAD IN EACH CELL: the motion map as above, and on it, in every cell of
//          the map (1 m) whose water runs, one chevron lying flat on the water, its point the way that cell's water runs, in the OPPOSITE of that cell's motion colour, larger the faster it runs
//          (from under half a cell to a whole one, on the speed view's scale); none on still water. It is the cell's own flux, read at the cell's middle, so each chevron is
//          one number of the map and not a blend. For the eye: a tool counts the motion view, not this one. J's WATER MOTION CHEVRONS place is this view.
//   onpicture: THE MOTION MAP AND ITS CHEVRONS LAID OVER THE REAL PICTURE:
//          the NORMAL view, the level lit and textured with its HUD, and the water drawn as it really is (its height, its waves, where it is drawn at all); over the water
//          alone the motion colour is laid at kAvPxCardOnPictureShare of full (ours: the water's own look and the floor under it still show through the rest), and the
//          chevrons whole. So the water is seen where it stands in the level, with the way it runs. Not the colour test view: nothing here is for a tool to count.
//          J's WATER MOTION ON THE PICTURE place is this view.
enum AvPxCardViewKind { kAvPxCardViewNormal = 0, kAvPxCardViewFlow = 1, kAvPxCardViewSpeed = 2, kAvPxCardViewMotion = 3, kAvPxCardViewChevrons = 4, kAvPxCardViewOnPicture = 5 };
double const kAvPxCardOnPictureShare = 0.6;   // ours: how much of a water pixel is its motion colour in the on-picture view (floodSnowSnow.psh holds the same number)

inline int &AvPxCardView_Mode()
{
	static int mode = kAvPxCardViewNormal;
	return mode;
}

// THE OLDER TWO GROUNDS, FOR A COMPARISON, -dev -rendercardtwogrounds. A water level's card is handed the level's own floors (water_floor_sheets.h): the first
// faces on the first sheet, every floor under cover on a sheet of its own, so a third floor has water; and the one water surface draws every floor's water in one
// mesh (flood_snow_draw.cpp). With the word the water lies on two sheets, the ground under the sky and the one under a cover, each drawn as a mesh of its own:
// the way before the floors, kept only to be compared with them until it is taken out. A snow level makes no floors either way: they are made in the map's
// under-cover pass, which runs for water alone (water_map.cpp)
inline bool &AvPxCardTwoGrounds_Asked()
{
	static bool asked = false;
	return asked;
}

// THE FIELD FROM THE GEOMETRY, COUNTED, -dev -rendercardfield. The water's places with the walls' cut, the field handed to the rule of neighbours, its ways and
// what water can reach over them (water_floor_places.h, water_field_handover.h, water_pairs.h, water_reach.h) are made at a water level's load and said in the
// log, and nothing reads them yet: without the word none of it is made, so a load does not pay for lines nothing uses. They are made with the floors, so not
// with -dev -rendercardtwogrounds, and not on a snow level (the map's under-cover pass runs for water alone, water_map.cpp)
inline bool &AvPxCardField_Asked()
{
	static bool asked = false;
	return asked;
}

// ONE SHEET'S WATER ALONE, FOR A TEST, -dev -rendercardsheet=N (N a single figure from 0 to 7; anything else leaves every sheet drawn, and the log says so):
// the water lies on sheets (water_tall.h), each with a mesh of its own, and where two meet it is hard to tell by eye whose water a pixel is. With the word
// only the ground mesh of sheet N is drawn (0: the ground under the sky's; 1: the ground under a cover's); the card steps every sheet all the same. -1: all
inline int &AvPxCardView_OnlySheet()
{
	static int sheet = -1;
	return sheet;
}

// (the word's number: one figure, 0 to 7, and then the word's end. False, and *sheet left, for anything else)
inline bool AvPxCardView_ReadSheet(char const *text, int *sheet)
{
	if (!text || !sheet || text[0] < '0' || text[0] > '7' || !(text[1] == '\0' || text[1] == ' ' || text[1] == '\t'))
	{
		return false;
	}

	*sheet = text[0] - '0';
	return true;
}

// THE CARD'S STEPS FOR EACH SIXTIETH OF A SECOND, FOR A TEST, -dev -rendercardsteps=N (N one of 1, 2, 4, 8, 16; anything else leaves the table's, and the log says why): the
// WATER's card then takes N steps for each 1/60 s, so its step (stepSeconds) is 1/(60 x N) and its most steps a frame (mostSteps) 16 x N, held to kAvPxCardMostStepsAFrame
// so a long frame still never stalls. WHY: one step moves at most a share of a cell's drop (the pipe's c), so deep water on a gentle slope is held to a fraction of the
// drop a step whatever the friction would let through; more, shorter steps a frame is the cheapest way to let more of it through. Everything that is worked out FROM
// the step follows it (the rain a step is the rate x the step, the speed the drawing reads is cell / step, the steps owed are counted by the step, the flux's constants
// take the step); the waves' own step (a sixtieth, snow_card_draw.cpp) stays. Snow's card is not touched. 0: not asked, the table's
inline int &AvPxCardMaterial_StepsAsked()
{
	static int steps = 0;
	return steps;
}

int const kAvPxCardMostStepsAFrame = 256;   // ours: the most steps a frame whatever N asks (16 x 16): a long frame catches up this far and no more

// reads N: exactly 1, 2, 4, 8 or 16, then a space, a tab or the end; false, and nothing set, for anything else (a launch word is outside input)
inline bool AvPxCardMaterial_ReadSteps(const char *text, int *value)
{
	if (!text || text[0] < '1' || text[0] > '9')
	{
		return false;
	}

	int number = text[0] - '0';
	int at = 1;

	if (text[1] >= '0' && text[1] <= '9')
	{
		number = number * 10 + (text[1] - '0');
		at = 2;
	}

	if ((text[at] != '\0' && text[at] != ' ' && text[at] != '\t') || !(number == 1 || number == 2 || number == 4 || number == 8 || number == 16))
	{
		return false;
	}

	*value = number;
	return true;
}

// The step of a card of this material and the most steps a frame, with the launch word's N applied to the water's (not to snow's, and not when it is not asked)
inline double AvPxCardMaterial_StepSecondsOf(AvPxCardMaterialNumbers const &row, int kind)
{
	int const asked = AvPxCardMaterial_StepsAsked();
	return asked > 0 && AvPxCardMaterial_IsWater(kind) ? row.stepSeconds / (double)asked : row.stepSeconds;
}

// THE WATER'S CLOCK, FOR A TEST, -dev -rendercardclock=N (N one of 1, 2, 4, 8; anything else leaves the clock as it is, and the log says why): the WATER's card then
// takes N of its steps for each step's length of real time, so the water lives N times as fast: it spreads, climbs, fills and drains N times as fast, and its rain
// and its sources pour N times as fast with it. THE STEP ITSELF IS NOT TOUCHED (its length, its friction, every sum): the water does what it did, sooner. This is
// not -rendercardsteps= above (shorter steps, the same water time). It costs N times the card's passes a frame. The waves a body makes keep real time (they
// answer the player). Snow's card is not touched. 0: not asked
inline int &AvPxCardMaterial_ClockAsked()
{
	static int clock = 0;
	return clock;
}

// reads N: exactly 1, 2, 4 or 8, then a space, a tab or the end; false, and nothing set, for anything else (a launch word is outside input)
inline bool AvPxCardMaterial_ReadClock(const char *text, int *value)
{
	if (!text || !(text[0] == '1' || text[0] == '2' || text[0] == '4' || text[0] == '8') || (text[1] != '\0' && text[1] != ' ' && text[1] != '\t'))
	{
		return false;
	}

	*value = text[0] - '0';
	return true;
}

// How many times as fast as real time a card of this material lives: the launch word's N for water; 1 for snow, for a kind that is none, and when not asked
inline int AvPxCardMaterial_ClockOf(int kind)
{
	int const asked = AvPxCardMaterial_ClockAsked();
	return (asked == 2 || asked == 4 || asked == 8) && AvPxCardMaterial_IsWater(kind) ? asked : 1;
}

// THE WAVES COUNTED EVERY N FRAMES, FOR A TEST, -dev -rendercardwavescount=N (N a whole number of frames from 10 to 300; anything else leaves it unasked, and the
// log says why): the card reads the waves bodies make back off the card every N frames and says how many texels stand off their water's level, the most and
// the sheet they lie on (snow_card_draw.cpp), as the probe's tell does every 300 frames. A walk through water lasts a second or so: this catches it. A read-back
// is a developer's measure only, never the game's. 0: not asked
inline int &AvPxCardMaterial_WavesCountAsked()
{
	static int frames = 0;
	return frames;
}

// reads N: a whole number from 10 to 300 (two or three figures), then a space, a tab or the end; false, and nothing set, for anything else (a launch word is outside input)
inline bool AvPxCardMaterial_ReadWavesCount(const char *text, int *value)
{
	if (!text || !value)
	{
		return false;
	}

	int number = 0, figures = 0;

	while (figures < 4 && text[figures] >= '0' && text[figures] <= '9')
	{
		number = number * 10 + (text[figures] - '0');
		figures++;
	}

	if (figures < 2 || figures > 3 || (text[figures] != '\0' && text[figures] != ' ' && text[figures] != '\t') || number < 10 || number > 300)
	{
		return false;
	}

	*value = number;
	return true;
}

// THE CARD'S TALLEST PICTURE HELD LOWER, FOR A TEST, -dev -rendercardmostrows=N (N one of 1024, 2048, 4096; anything else leaves the card's own, and the log says why):
// the water's card then takes N rows as its most a picture may have, when that is lower than the device's own (D3DCAPS9 MaxTextureHeight), so a run on a card
// that makes tall pictures shows what an older card does with a level whose sheets do not all fit (water_tall.h AvPxTall_SheetsThatFit: the first ones that
// fit are held, the rest are left out and said). Nothing else of the card changes. 0: not asked
inline int &AvPxCardMaterial_MostRowsAsked()
{
	static int rows = 0;
	return rows;
}

// reads N: exactly 1024, 2048 or 4096, then a space, a tab or the end; false, and nothing set, for anything else (a launch word is outside input)
inline bool AvPxCardMaterial_ReadMostRows(const char *text, int *value)
{
	if (!text || !value)
	{
		return false;
	}

	char const *const heights[3] = { "1024", "2048", "4096" };

	for (int h = 0; h < 3; h++)
	{
		if (strncmp(text, heights[h], 4) == 0 && (text[4] == '\0' || text[4] == ' ' || text[4] == '\t'))
		{
			*value = 1024 << h;
			return true;
		}
	}

	return false;
}

// The most rows a picture of the card may have: the device's own (0 when it would not say), held to the launch word's N when that is asked and lower
inline int AvPxCardMaterial_MostRowsOf(int deviceRows)
{
	int const asked = AvPxCardMaterial_MostRowsAsked();

	return (asked == 1024 || asked == 2048 || asked == 4096) && asked < deviceRows ? asked : deviceRows;
}

// (the most steps a frame follows both words: N shorter steps and a clock N times as fast each owe N times the steps, so a long frame catches up as far as before)
inline int AvPxCardMaterial_MostStepsOf(AvPxCardMaterialNumbers const &row, int kind)
{
	int const asked = AvPxCardMaterial_StepsAsked();
	long long const times = (asked > 0 && AvPxCardMaterial_IsWater(kind) ? (long long)asked : 1LL) * (long long)AvPxCardMaterial_ClockOf(kind);
	long long const most = (long long)row.mostSteps * times;
	return most > (long long)kAvPxCardMostStepsAFrame && times > 1 ? kAvPxCardMostStepsAFrame : (int)most;
}

// RAIN ONLY WHERE THERE IS SKY, AND A CEILING'S BACK DRAINS (2026-12-24). A level with no weather of its own, made to rain on every module by a developer's word, has no sky over its rooms: the line
// from above lands on the BACKS OF CEILINGS, the outside of the level's shell. Rain was made there all the same: on one level nine tenths of the storm stood on
// those backs, metres deep, drawn by nothing and feeding falls nobody could account for. So:
//   the rain is made only on REAL GROUND: a cell whose floor is not a ceiling's back (avpx_weather_buildup.h AvPxBuildUp_FloorIsACeilingsBack: the one asker,
//   which the water's ground and its veils already go by). A level with its own weather has no such floor, and nothing changes there;
//   water that still REACHES a ceiling's back (off a real roof's edge, off a slab's end) DRAINS AWAY: a tenth of what the cell holds each sixtieth of a second
//   (ours), told for the step's own length so that more, shorter steps drain the same. Nothing is drawn there, so nothing is seen to go.
// The card is told by the cells picture's second number, the cell's share of the rain: 1 on real ground, and UNDER NOTHING on a ceiling's back, which the
// card's passes read as "no rain, and it drains" (snowCardFall.psh, snowCardSeed.psh)
float const kAvPxCardShareOnABack = -1.0f;
double const kAvPxCardBackDrains = 0.1;         // of what a ceiling's back holds, each kAvPxCardBackDrainsSeconds (ours)
double const kAvPxCardBackDrainsSeconds = 1.0 / 60.0;

inline float AvPxCardMaterial_RainShareOf(bool onACeilingsBack)
{
	return onACeilingsBack ? kAvPxCardShareOnABack : 1.0f;
}

// what a ceiling's back keeps of its water over a step of stepSeconds: all of it for a step of no length (or one that is no number), nothing for an endless one
inline double AvPxCardMaterial_BackKeeps(double stepSeconds)
{
	if (!(stepSeconds > 0.0))
	{
		return 1.0;
	}

	double const kept = pow(1.0 - kAvPxCardBackDrains, (stepSeconds < 3600.0 ? stepSeconds : 3600.0) / kAvPxCardBackDrainsSeconds);

	return kept >= 0.0 && kept <= 1.0 ? kept : 0.0;
}

// THE MOST OF A CELL'S WATER ONE PIPE MAY SEND IN A STEP AT THE SPEED'S CEILING (speedCapMms x stepSeconds / the cell): a quarter, so that a cell's four pipes
// together never ask for more than it holds. The water's own numbers come to a sixth (10 m/s, 1/60 s, a 1 m cell)
double const kAvPxCardMostSpeedShare = 0.25;

// THE FRICTION'S ROUGHNESS, Manning's n: the least and the most the word (-dev -rendercardroughness=N) and the level's record (flood_settings.h, in thousandths) take
double const kAvPxCardLeastRoughness = 0.010;
double const kAvPxCardMostRoughness = 0.100;

// THE FRICTION'S ROUGHNESS FOR A TEST, -dev -rendercardroughness=N (Manning's n, kAvPxCardLeastRoughness to kAvPxCardMostRoughness: "0.013", "0.03", "0.1"; anything else leaves the table's, and the log says why). -1: not asked
inline double &AvPxCardMaterial_RoughnessAsked()
{
	static double roughness = -1.0;
	return roughness;
}

// reads N: "0." and one to three digits (or "0.1"), then a space, a tab or the end, held between kAvPxCardLeastRoughness and kAvPxCardMostRoughness, each with half a thousandth to spare
// (the digits are read as a sum of places, so the edge itself must not be lost to it); false, and nothing set, for anything else
inline bool AvPxCardMaterial_ReadRoughness(const char *text, double *value)
{
	if (!text || text[0] != '0' || text[1] != '.')
	{
		return false;
	}

	double number = 0.0, place = 0.1;
	int digits = 0;

	while (digits < 3 && text[2 + digits] >= '0' && text[2 + digits] <= '9')
	{
		number += (double)(text[2 + digits] - '0') * place;
		place /= 10.0;
		digits++;
	}

	char const end = text[2 + digits];

	if (digits == 0 || (end != '\0' && end != ' ' && end != '\t') || number < kAvPxCardLeastRoughness - 0.0005 || number > kAvPxCardMostRoughness + 0.0005)
	{
		return false;
	}

	*value = number;
	return true;
}

// THE MOST OF THE WATER'S STEP'S WEIGHTING (water_step.h calm), where the water is slow for its depth: ours, the method's own number (its paper's weight 0.9)
double const kAvPxCardStepCalm = 0.1;

// THE WATER'S FLOW VIEW: -dev -rendercardview=flow (winmain.cpp; whole word, anything else leaves the normal view and says so). With water the ground pass is then opaque and draws, wherever the card
// has 0.1 mm or more, one flat blue by the depth with a pattern slid along the flow at the true speed: no light, no fresnel, no gloss, no ripples, no foam; and the little map is bigger. Water
// without the switch, and snow, are as they were.
inline bool AvPxCardView_Flow()
{
	return AvPxCardView_Mode() == kAvPxCardViewFlow;
}

// HOW HARD BODIES PUSH THE WATER, -dev -rendercardwave=N: N whole mm, the height of the bump a moving
// body carries (the table's waveMm, 40, when not said). A bigger number makes a body's waves on the water taller; 0 and they push nothing. The range is 0 to
// kAvPxCardMostWaveMm: 3000 since 2026-12-23. It is THE ONE
// NUMBER for the most: the wave's shader is sent it (snow_card_draw.cpp, with the bump) and holds the bump, every texel of the wave picture and how fast a texel
// may change by it, so the word, the bump and the picture can never be three limits. A bump is still never taller than the water it is in (snowCardWaves.psh), so
// a 3 m bump needs 3 m of water. Anything else leaves the table's, and the log says why. -1: not asked
int const kAvPxCardMostWaveMm = 3000;

inline double &AvPxCardMaterial_WaveAsked()
{
	static double wave = -1.0;
	return wave;
}

// reads N: one to four digits and nothing else before a space, a tab or the end (no sign, no point), at most kAvPxCardMostWaveMm; false, and nothing set, for anything else
// (a launch word is outside input)
inline bool AvPxCardMaterial_ReadWave(const char *text, double *value)
{
	if (!text || !value)
	{
		return false;
	}

	int number = 0, digits = 0;

	while (digits < 4 && text[digits] >= '0' && text[digits] <= '9')
	{
		number = number * 10 + (text[digits] - '0');
		digits++;
	}

	if (digits == 0 || (text[digits] != '\0' && text[digits] != ' ' && text[digits] != '\t') || number > kAvPxCardMostWaveMm)
	{
		return false;
	}

	*value = (double)number;
	return true;
}

// HOW MUCH OF ITS FLOOR THE SHALLOWEST WATER HIDES, -dev -rendercardclear=N: N whole percent, the table's 5 when not said (thin water down to 5%, the same day). The water's cover then rises evenly from N to 90% at a metre of water, the same from
// any angle. The range is ours: from kAvPxCardLeastClear (1: never 0, by the words above) to kAvPxCardMostClear (90: the deep water's own, so shallow never hides more than deep).
// Anything else leaves the table's, and the log says why. -1: not asked
int const kAvPxCardLeastClear = 1;
int const kAvPxCardMostClear = 90;

inline double &AvPxCardMaterial_ClearAsked()
{
	static double clear = -1.0;
	return clear;
}

// reads N: one or two digits and nothing else before a space, a tab or the end (no sign, no point), from kAvPxCardLeastClear to kAvPxCardMostClear; false, and nothing set, for
// anything else (a launch word is outside input)
inline bool AvPxCardMaterial_ReadClear(const char *text, double *value)
{
	if (!text || !value)
	{
		return false;
	}

	int number = 0, digits = 0;

	while (digits < 2 && text[digits] >= '0' && text[digits] <= '9')
	{
		number = number * 10 + (text[digits] - '0');
		digits++;
	}

	if (digits == 0 || (text[digits] != '\0' && text[digits] != ' ' && text[digits] != '\t') || number < kAvPxCardLeastClear || number > kAvPxCardMostClear)
	{
		return false;
	}

	*value = (double)number;
	return true;
}

// THE STRENGTH OF THE SKY'S LIGHT ON THE WATER, 0 to 1 (ours): the water lying on the ground takes it (floodSnowSnow.psh Clock.y) and so does the rain that falls into
// it (rain.vsh Sky.x), so the two are lit alike. One number until the level's own hour and sky feed it
float const kAvPxWaterSkyLight = 0.85f;

// THE RAIN SEEN FOLLOWS THE RAIN THE CARD FILLS WITH. The drops in the air were one pool for the level at one see-through, whatever the build-up's multiplier: a flood that filled a
// hundred times faster fell out of the same thin rain. Now the rain's look is worked out from the millimetres an hour the card really fills with
// (avpx_weather_buildup.h AvPxCardWater_RainMmPerHour): at the table's own 50 (heavy rain) it is drawn as it always was, and each time that DOUBLES it gets heavier, two ways:
//   MORE DROPS: the level's pool is all in use at 50 (Stranded: 131,040 of AvPx's 131,072), so the same drops are drawn again, each time further down their own
//   columns (rain.vsh Sky.y), one more time for every two doublings, at most kAvPxRainMostPasses times. A drop still starts at the sky and stops at its roof or floor.
//   MORE SEEN: each streak is less see-through, a sixth more for every doubling, at most twice.
// The numbers are ours, and a look's, not a count of real drops (real heavy rain is hundreds of drops in every cubic metre). Rain that is not water on the card keeps
// the look it always had.
struct AvPxRainLook
{
	int passes;    // how many times over the level's drops are drawn, 1 to kAvPxRainMostPasses
	float alpha;   // how much of a streak is seen, 0 to 1
};

double const kAvPxRainLookFrom = 50.0;       // mm an hour: the rain drawn as it always was (once, at 32 of 255)
int const kAvPxRainLookMost = 180000;        // mm an hour: the most the card can fill with (50 at the build-up's highest multiplier, 3600)
int const kAvPxRainMostPasses = 6;
float const kAvPxRainAlpha = 32.0f / 255.0f; // the streak's see-through as it always was
// A STREAK'S HALF-WIDTH FOR EACH UNIT IT IS FROM THE EYE (ours; rain.vsh Sky.z): 0.0015 makes a streak about 3 mm wide a metre away (a few pixels) and the game's own
// 40 mm from 13 m out, where the game's drop was 40 mm wide at any distance: a wedge two degrees wide, a metre from the eye
float const kAvPxRainNearWidth = 0.0015f;

// The look for a rain of this many mm an hour. Anything that is not a number above 50 (0 for "not water on the card", a negative, not a number at all) gets the look it always had
inline AvPxRainLook AvPxRain_LookFor(double mmPerHour)
{
	AvPxRainLook look = { 1, kAvPxRainAlpha };

	if (!(mmPerHour > kAvPxRainLookFrom))
	{
		return look;
	}

	// how many times 50 doubles into it, whole doublings only, counted by halving (never more than 12 turns, whatever comes in)
	int doublings = 0;

	for (double times = mmPerHour / kAvPxRainLookFrom; times >= 2.0 && doublings < 12; times /= 2.0)
	{
		doublings++;
	}

	int const passes = 1 + doublings / 2;
	float const stronger = 1.0f + (float)doublings / 6.0f;

	look.passes = passes < kAvPxRainMostPasses ? passes : kAvPxRainMostPasses;
	look.alpha = kAvPxRainAlpha * (stronger < 2.0f ? stronger : 2.0f);
	return look;
}

// HOW FAR DOWN ITS COLUMN a pass's drops are moved, as a share of the fall, 0 to 1: the first pass not at all, each next one by the golden share more (0.618...), which never
// lands two passes' drops together and never lines them up evenly
inline float AvPxRain_PassShift(int pass)
{
	if (pass <= 0 || pass >= kAvPxRainMostPasses)
	{
		return 0.0f;
	}

	float const shift = (float)pass * 0.618034f;

	return shift - (float)(int)shift;
}

// THE RAIN DRAWN AS ANOTHER RAIN, -dev -renderrainlook=N: N whole mm an hour, kAvPxRainLookFrom to kAvPxRainLookMost; the rain in the air is then drawn as that rain, whatever
// the card fills with (the flood itself does not change). For seeing one flood under several rains. The range is ours. Anything else leaves it following the card, and the
// log says why. -1: not asked
inline double &AvPxRain_LookAsked()
{
	static double look = -1.0;
	return look;
}

// reads N: one to six digits and nothing else before a space, a tab or the end (no sign, no point), kAvPxRainLookFrom to kAvPxRainLookMost; false, and nothing set, for
// anything else (a launch word is outside input)
inline bool AvPxRain_ReadLook(const char *text, double *value)
{
	if (!text || !value)
	{
		return false;
	}

	int number = 0, digits = 0;

	while (digits < 6 && text[digits] >= '0' && text[digits] <= '9')
	{
		number = number * 10 + (text[digits] - '0');
		digits++;
	}

	if (digits == 0 || (text[digits] != '\0' && text[digits] != ' ' && text[digits] != '\t') || number < (int)kAvPxRainLookFrom || number > kAvPxRainLookMost)
	{
		return false;
	}

	*value = (double)number;
	return true;
}

// The rain the drops are drawn as, in mm an hour: what the launch word asked, else what the card fills with (0 when it is not water on the card)
inline double AvPxRain_LookMmPerHour(double cardFillsWith)
{
	return AvPxRain_LookAsked() > 0.0 ? AvPxRain_LookAsked() : cardFillsWith;
}

// HOW MUCH THE FLOOR SHAKES THROUGH MOVING WATER, -dev -rendercardshake=N: N whole pixels, the table's shakePixels (40) when not said: how far a
// ripple at its steepest moves the floor's picture, a metre from the eye, on a screen 1080 lines high. A bigger number shakes more; 0 and the floor is still (and the frame
// behind the water is not copied). It is a look's number, not the bending of light: through 2 mm of real water a floor moves a quarter of a millimetre, which nobody
// sees, and what was asked for is a sign of the water's speed. The range is ours: 0 to kAvPxCardMostShake. Anything else leaves the table's, and the log says why. -1: not asked
int const kAvPxCardMostShake = 200;

inline double &AvPxCardMaterial_ShakeAsked()
{
	static double shake = -1.0;
	return shake;
}

// reads N: one to three digits and nothing else before a space, a tab or the end (no sign, no point), at most kAvPxCardMostShake; false, and nothing set, for anything else
// (a launch word is outside input)
inline bool AvPxCardMaterial_ReadShake(const char *text, double *value)
{
	if (!text || !value)
	{
		return false;
	}

	int number = 0, digits = 0;

	while (digits < 3 && text[digits] >= '0' && text[digits] <= '9')
	{
		number = number * 10 + (text[digits] - '0');
		digits++;
	}

	if (digits == 0 || (text[digits] != '\0' && text[digits] != ' ' && text[digits] != '\t') || number > kAvPxCardMostShake)
	{
		return false;
	}

	*value = (double)number;
	return true;
}

// The shake in use for a material: what the launch word asked, else the table's
inline double AvPxCardMaterial_Shake(int material)
{
	return AvPxCardMaterial_ShakeAsked() >= 0.0 ? AvPxCardMaterial_ShakeAsked() : AvPxCardMaterial_Numbers(material).shakePixels;
}

// HOW MUCH OF THE SKY'S MIRROR LIES OVER THE FLOOR SEEN THROUGH THE WATER, -dev -rendercardmirror=N:
// N whole percent, the table's mirrorPercent (100) when not said. 100 lays on all the angle shows (2% looking straight down, all of it along the surface); 0 lays on none, and
// the water is as it was with the shake alone. The range is ours: 0 to 100. Anything else leaves the table's, and the log says why. -1: not asked
int const kAvPxCardMostMirror = 100;

inline double &AvPxCardMaterial_MirrorAsked()
{
	static double mirror = -1.0;
	return mirror;
}

// reads N: one to three digits and nothing else before a space, a tab or the end (no sign, no point), at most kAvPxCardMostMirror; false, and nothing set, for anything else
// (a launch word is outside input)
inline bool AvPxCardMaterial_ReadMirror(const char *text, double *value)
{
	if (!text || !value)
	{
		return false;
	}

	int number = 0, digits = 0;

	while (digits < 3 && text[digits] >= '0' && text[digits] <= '9')
	{
		number = number * 10 + (text[digits] - '0');
		digits++;
	}

	if (digits == 0 || (text[digits] != '\0' && text[digits] != ' ' && text[digits] != '\t') || number > kAvPxCardMostMirror)
	{
		return false;
	}

	*value = (double)number;
	return true;
}

// The mirror in use for a material, percent: what the launch word asked, else the table's
inline double AvPxCardMaterial_Mirror(int material)
{
	return AvPxCardMaterial_MirrorAsked() >= 0.0 ? AvPxCardMaterial_MirrorAsked() : AvPxCardMaterial_Numbers(material).mirrorPercent;
}

#endif
