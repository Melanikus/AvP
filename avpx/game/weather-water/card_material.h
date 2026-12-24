// card_material.h: THE CARD BUILD-UP'S MATERIAL, SNOW OR WATER: this one table holds BOTH. Written 2026-12-23 for the AvP port (the rain and snow proof of concept).
//
// Asked for in these words, relayed: "the water version of our current system with faster flowing water instead of snow". The card's build-up (snow_card_draw.cpp, snowCard*.psh)
// steps a field a cell a texel, and every pass reads it; what makes it SNOW or WATER is a few numbers and one rule, kept here and chosen by one launch word:
//   -dev -rendercardmaterial=water | waterpairs | snow   (snow when not said; with snow every number below is the one the build-up always had, so nothing changes)
// Water needs the card (-rendersnowcard), the cut (-rendersnowcover=cut) and rain (-renderweather=rain); asked without them it is left as snow and the log says why.
// SNOW spreads by how FULL each cell is of what it holds (a smoothing: it never pools or runs downhill). WATER spreads by the SURFACE (ground and its small unevenness
// less the depth): from the higher surface to the lower, so it runs downhill and fills hollows; each pair moves the spread's share of the surface's difference, held to a quarter of what
// the giver has (the same both ways round, so what one gives the other gets: nothing is made or lost, and it is stable up to a spread of 0.25). Faster water is more steps, not a
// bigger share: a step of 1/60 s and up to 16 a frame. A lip's high cell sheds everything past its hold, which for water is none.
// WATER BY THE FLUX ("water"): each cell keeps what it sends toward each of its four neighbours (the FLUX, a picture on the card, virtual pipes): a pipe's outflow grows with the
// drop of the surface to that neighbour, can keep a share (damp) of the last step's, is cut by friction (Manning's speed for its depth and slope) and all four are scaled
// so a cell never sends more than it has. Both cells of a pair read the one number, so nothing is made or lost. A pipe crosses a ground difference up to pipeLimit (one 1 m cell at 45 degrees),
// and a lip is only past it, so each drop has ONE way. "waterpairs" is the water without it (the pair rule: no flux, 300 mm pipes, every lip as the snow has them): the control. The flux is
// read by the ground's pixel shader to tell running water from still, and the colour view counts them apart.
// The drawing takes water's look from the same table (a thin flat film, a pool line that a few mm of water passes, a dark glossy surface).

#ifndef CARD_MATERIAL_H
#define CARD_MATERIAL_H

#include <math.h>   // pow: what a ceiling's back keeps over a step (AvPxCardMaterial_BackKeeps)

enum AvPxCardMaterialKind { kAvPxCardMaterialSnow = 0, kAvPxCardMaterialWater = 1, kAvPxCardMaterialWaterPairs = 2 };

inline bool AvPxCardMaterial_IsWater(int kind)
{
	return kind == kAvPxCardMaterialWater || kind == kAvPxCardMaterialWaterPairs;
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
	double capMm;         // mm a cell holds at most; 0: the build-up's own for each cell (the snow's drifts against a wall). WATER: 10 m (ours; asked in these words, relayed
	                      // 2026-12-23: "it needs to go meters not 1/2 meter", "Like snow that can grow up to the level's height"): a bound only, so a pool fills a basin to its rim.
	                      // Past about 2 m of water a 32-bit depth no longer takes x1 rain's 0.0002 mm a step, so a deep pool there rises by its inflow alone
	float liftCap;        // mm: the most the drawn film stands over its floor (water; 0: the snow's mounds)
	float poolDepth;      // mm: the depth at which the pool line is fully passed (floodSnowSnow.psh PoolOver: 120 for snow)
	bool flux;            // water with momentum: the flux pictures (below); false: the pair rule
	double fluxSpread;    // c: the share of the surface's drop to a neighbour a pipe gets each step
	double damp;          // the share of the last step's outflow a pipe keeps (0 is no momentum). WATER: 0. With 0.9 the deep pools shivered at a high
	                      // build-up (each uneven fall into a pool was carried across it, back and forth, step by step, and the mesh follows the water's level); on a slope it
	                      // did nothing, the friction sets every speed there. Seen and settled in the game (in these words, relayed 2026-12-23: "-rendercarddamp=0 ... This fixed
	                      // the flicker at 1000 yes"). -dev -rendercarddamp=N still tries another
	double movingMms;     // mm a second: water running at least this fast (over 1 mm deep) is MOVING, else still
	double roughness;     // Manning's n for the pipes' friction (0.013 smooth concrete, 0.03 stone; ours 0.025, -rendercardroughness= for a test); 0 for snow
	double speedCapMms;   // mm a second: no pipe sends faster than this; 0 for snow. 10 m/s since 2026-12-23 (asked in these words, relayed: "the max speed of a bad
	                      // deep flood going down that path is 10m/s", then "10m/s will cover us leave it at that", and "A natural rapid, like colorado river, is
	                      // half that at most (4m/s) so 10m/s is our max absolute value"; 3 m/s, ours, before). It is the CEILING: the friction (roughness, above)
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
	double shallowPercent; // percent: how much of its floor the SHALLOWEST water hides (5, asked for in these words, relayed 2026-12-23: "I want the zebra stripes out and the down to 5% alpha thin
	                      // water next"; it was 30, after "at most down to 30% visibility"; -rendercardclear= for another); it rises evenly to 90% at a metre of water. 0 for snow
	double shakePixels;   // pixels: how far the floor seen THROUGH moving water is moved on the screen by a ripple at its steepest, a metre from the eye, on a screen 1080 lines
	                      // high (floodSnowSnow.psh THE FLOOR SHAKES THROUGH MOVING WATER; ours, 40; -rendercardshake= for another); 0: no shake. 0 for snow
	double mirrorPercent; // percent: how much of the sky's mirror, by the angle it is seen at, is laid OVER the floor seen through the water (floodSnowSnow.psh THE SKY ON TOP;
	                      // ours, 100: all of it; -rendercardmirror= for another); 0: none, and the sky stays in the water's own colour, thinned by its alpha. 0 for snow
};

inline AvPxCardMaterialNumbers AvPxCardMaterial_Numbers(int kind)
{
	if (kind == kAvPxCardMaterialWater)
	{
		return { 1.0 / 60.0, 16, 0.2, 0.0, 10000.0, 40.0f, 8.0f, true, 0.2, 0.0, 500.0, 0.025, 10000.0, 50.0, 10.0, 1000.0, 40.0, 5.0, 40.0, 100.0 };   // moving from 500 mm/s (asked in these words, relayed: "I want 0.5 m/s"): the one constant every reader takes
	}

	if (kind == kAvPxCardMaterialWaterPairs)
	{
		return { 1.0 / 60.0, 16, 0.2, 0.0, 10000.0, 40.0f, 8.0f, false, 0.0, 0.0, 0.0, 0.0, 0.0, 50.0, 0.0, 0.0, 0.0, 5.0, 40.0, 100.0 };   // the pair rule: the control (the same rain as the water's, so the two compare)
	}

	return { 1.0 / 30.0, 8, -1.0, 150.0, 0.0, 0.0f, 120.0f, false, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 };   // snow: the steps of 1/30 s, at most 8 a frame, a lip's hold 150 mm (kAvPxSnowLipHold), as before
}

// THE VIEWS OF THE WATER, -dev -rendercardview=flow | speed | motion | chevrons | onpicture (whole words; anything else leaves the normal view and says so):
//   flow:  see below. speed: the colour view's water, its B carrying the water's SPEED (64 + 191 x log2(1 + mm/s) / log2(10001), 0 to 10000 mm/s) instead of its depth, so a run's bins show how
//          much of the sheet runs over the moving line.
//   motion: THE WATER'S MOTION MAP, flat (asked for in these words, relayed 2026-12-23: "I want, when pressing J to see a flat shader of the water motion map"): in the colour view the
//          water is coloured by the card's flux alone, no light, no texture. THE COLOUR, so a tool can count it: STILL water (under the sheen's floor, 10 mm a second, or no flux) is
//          grey, 128 128 128. RUNNING water has a HUE for the way it runs seen from above (the colour wheel: red toward +x, yellow-green a quarter turn on toward +z, cyan toward -x,
//          violet toward -z) and a BRIGHTNESS for its speed on the speed view's own scale (its largest number = 64 + 191 x log2(1 + mm/s) / log2(10001)); the colour is three quarters
//          full, so its smallest number is a quarter of its largest and never 0: the level round it is drawn in red alone. J's WATER MOTION place is this view (d3d_render.cpp).
//   chevrons: THE MOTION MAP WITH AN ARROWHEAD IN EACH CELL (asked for in these words, relayed 2026-12-23: "Can you draw little direction chevrons shader for my monkey brain to see
//          on top of water surface on a grid in perspective?", "add a water motion+chevrons please as another view mode"): the motion map as above, and on it, in every cell of
//          the map (1 m) whose water runs, one chevron lying flat on the water, its point the way that cell's water runs, in the OPPOSITE of that cell's motion colour (asked, relayed: "Draw them invering the clors
//          they don't have (i.e. green max/aligend direction has a chevron of color red+blue)": one less each of the cell's three numbers), larger the faster it runs
//          (from under half a cell to a whole one, on the speed view's scale); none on still water. It is the cell's own flux, read at the cell's middle, so each chevron is
//          one number of the map and not a blend. For the eye: a tool counts the motion view, not this one. J's WATER MOTION CHEVRONS place is this view.
//   onpicture: THE MOTION MAP AND ITS CHEVRONS LAID OVER THE REAL PICTURE (asked for in these words, relayed 2026-12-23: "I need to see the normals and chevrons rendered on
//          top of the real water mesh, I saw a bug on water level that required me to switch views back to see it was really water overflowing from one side to the other"):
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

// A SHEET A FLOOR, WHILE IT IS BEING BUILT, -dev -rendercardfloors (water_floor_sheets.h; asked for in these words, relayed 2026-12-24: "Stacking water by floor
// is what I wanted next"). With the word the card is handed the level's own floors: the first faces on the first sheet, every floor under cover on a sheet of
// its own, so a third floor has water. Without it the water lies on two sheets, as it did. THE WORD IS HERE ONLY UNTIL THE DRAWING DRAWS A MESH A SHEET: until
// then a level with more than two sheets is drawn by the two meshes there are, and what is drawn under cover reads the wrong sheet. When the drawing is done
// the word goes and the floors are the way
inline bool &AvPxCardFloors_Asked()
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

// THE FLUX'S DAMP FOR A TEST, -dev -rendercarddamp=N (N from 0 to 0.99: "0", "0.9", "0.85"; anything else leaves the table's, and the log says why): damp 0 and damp 0.9 run without a rebuild.
// -1: not asked, the table's
inline double &AvPxCardMaterial_DampAsked()
{
	static double damp = -1.0;
	return damp;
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

inline int AvPxCardMaterial_MostStepsOf(AvPxCardMaterialNumbers const &row, int kind)
{
	int const asked = AvPxCardMaterial_StepsAsked();
	long long const most = asked > 0 && AvPxCardMaterial_IsWater(kind) ? (long long)row.mostSteps * (long long)asked : (long long)row.mostSteps;
	return most > (long long)kAvPxCardMostStepsAFrame && asked > 0 && AvPxCardMaterial_IsWater(kind) ? kAvPxCardMostStepsAFrame : (int)most;
}

// RAIN ONLY WHERE THERE IS SKY, AND A CEILING'S BACK DRAINS (2026-12-24; asked for in these words, relayed, of two ways to deal with rain landing on the outside
// of rooms: "I would think B and if anything falls outsid drains as a safeguard right?", and of a level with no open sky: "B yes, if they apply water and there
// is no open sky we see nothing"). A level with no weather of its own, made to rain on every module by a developer's word, has no sky over its rooms: the line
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

// THE FRICTION'S ROUGHNESS FOR A TEST, -dev -rendercardroughness=N (Manning's n, 0.010 to 0.100: "0.013", "0.03", "0.1"; anything else leaves the table's, and the log says why). -1: not asked
inline double &AvPxCardMaterial_RoughnessAsked()
{
	static double roughness = -1.0;
	return roughness;
}

// reads N: "0." and one to three digits (or "0.1"), then a space, a tab or the end, held between 0.010 and 0.100; false, and nothing set, for anything else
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

	if (digits == 0 || (end != '\0' && end != ' ' && end != '\t') || number < 0.0095 || number > 0.1005)
	{
		return false;
	}

	*value = number;
	return true;
}

// THE WATER'S STEP WITH A FLOW THAT KEEPS GOING, FOR A PROOF, -dev -rendercardstep=inertial (the whole word; "pipes" names the table's own step; anything else leaves
// the table's, and the log says why). The table's step moves a share of the surface's drop between two cells each step, whatever the depth, so deep water on a
// gentle slope crawls (measured: water_flow_tell.h). With the word the card's flux pass runs the step of water_step.h in its place: each pair keeps its flow,
// gravity pushes it by the depth, a fall carries the weir's flow or what arrives. Nothing else changes: the same pictures, the same fall, lips and read.
// It is a proof to be looked at: the table's step stays the one the game runs when the word is not given
enum AvPxCardStepKind { kAvPxCardStepPipes = 0, kAvPxCardStepInertial = 1 };
double const kAvPxCardStepCalm = 0.1;   // ours: the most of the new step's weighting (water_step.h calm), where the water is slow for its depth

inline int &AvPxCardMaterial_StepKindAsked()
{
	static int kind = kAvPxCardStepPipes;
	return kind;
}

// reads the word: exactly "inertial" or "pipes", then a space, a tab or the end; false, and nothing set, for anything else (a launch word is outside input)
inline bool AvPxCardMaterial_ReadStepKind(const char *text, int *kind)
{
	char const *const words[2] = { "pipes", "inertial" };

	for (int w = 0; text && w < 2; w++)
	{
		size_t at = 0;

		while (words[w][at] != '\0' && text[at] == words[w][at])
		{
			at++;
		}

		if (words[w][at] == '\0' && (text[at] == '\0' || text[at] == ' ' || text[at] == '\t'))
		{
			*kind = w == 1 ? kAvPxCardStepInertial : kAvPxCardStepPipes;
			return true;
		}
	}

	return false;
}

// reads N: "0", or "0." and one or two digits (so 0 to 0.99), then a space, a tab or the end; false, and nothing set, for anything else (a launch word is outside input)
inline bool AvPxCardMaterial_ReadDamp(const char *text, double *value)
{
	if (!text || text[0] != '0')
	{
		return false;
	}

	if (text[1] == '\0' || text[1] == ' ' || text[1] == '\t')
	{
		*value = 0.0;
		return true;
	}

	if (text[1] != '.' || text[2] < '0' || text[2] > '9')
	{
		return false;
	}

	double number = (double)(text[2] - '0') / 10.0;
	int at = 3;

	if (text[3] >= '0' && text[3] <= '9')
	{
		number += (double)(text[3] - '0') / 100.0;
		at = 4;
	}

	if (text[at] != '\0' && text[at] != ' ' && text[at] != '\t')
	{
		return false;
	}

	*value = number;
	return true;
}

// THE WATER'S FLOW VIEW (asked for in these words, relayed: "I want to see the water flowing texture with no effects"; intent, ours: "The water's own texture flows at the field's speed, with
// nothing else on it."): -dev -rendercardview=flow (winmain.cpp; whole word, anything else leaves the normal view and says so). With water the ground pass is then opaque and draws, wherever the card
// has 0.1 mm or more, one flat blue by the depth with a pattern slid along the flow at the true speed: no light, no fresnel, no gloss, no ripples, no foam; and the little map is bigger. Water
// without the switch, and snow, are as they were.
inline bool AvPxCardView_Flow()
{
	return AvPxCardView_Mode() == kAvPxCardViewFlow;
}

// HOW HARD BODIES PUSH THE WATER, -dev -rendercardwave=N (asked in these words, relayed 2026-12-23: "I want deformable water strenght"): N whole mm, the height of the bump a moving
// body carries (the table's waveMm, 40, when not said). A bigger number makes a body's waves on the water taller; 0 and they push nothing. The range is 0 to
// kAvPxCardMostWaveMm: 3000 since 2026-12-23 (asked in these words, relayed: "I want water deform to go to 3000 is it possible?"; 300, ours, before). It is THE ONE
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

// HOW MUCH OF ITS FLOOR THE SHALLOWEST WATER HIDES, -dev -rendercardclear=N (asked in these words, relayed 2026-12-23: "But 30% might be too much?", after "never 0%, at most
// down to 30% visibility and 90% on deep water"): N whole percent, the table's 5 when not said ("the down to 5% alpha thin water", the same day). The water's cover then rises evenly from N to 90% at a metre of water, the same from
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

// THE RAIN SEEN FOLLOWS THE RAIN THE CARD FILLS WITH (asked for in these words, relayed 2026-12-23: "Rain is dark and doesn't correspond to the flood, can we fix?", and to
// both readings, colour and amount: "Both"). The drops in the air were one pool for the level at one see-through, whatever the build-up's multiplier: a flood that filled a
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

// HOW MUCH THE FLOOR SHAKES THROUGH MOVING WATER, -dev -rendercardshake=N (asked for in these words, relayed 2026-12-23: "The shaky trhough the water is what shwos it's speed at
// low alpha/high transparency", "When I see through moving water I want to see the fresnel effect"): N whole pixels, the table's shakePixels (40) when not said: how far a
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

// HOW MUCH OF THE SKY'S MIRROR LIES OVER THE FLOOR SEEN THROUGH THE WATER, -dev -rendercardmirror=N (asked for in these words, relayed 2026-12-23: "When I see through moving
// water I want to see the fresnel effect"; then, put to him as a reflection on top that grows at low angles and ripples with the flow: "Cool, tell me when I can see it"):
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
