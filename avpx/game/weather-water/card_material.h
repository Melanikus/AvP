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
// WATER WITH MOMENTUM ("water", the flux): each cell keeps what it sends toward each of its four neighbours (the FLUX, a picture on the card, virtual pipes): a pipe's outflow grows with the
// drop of the surface to that neighbour, keeps damp of the last step's (a stream keeps going), is cut by friction (at most vMax x step / cell of the depth leaves in a step) and all four are scaled
// so a cell never sends more than it has. Both cells of a pair read the one number, so nothing is made or lost. A pipe crosses a ground difference up to pipeLimit (one 1 m cell at 45 degrees),
// and a lip is only past it, so each drop has ONE way. "waterpairs" is the water without it (the pair rule: no flux, 300 mm pipes, every lip as the snow has them): the control. The flux is
// read by the ground's pixel shader to tell running water from still, and the colour view counts them apart.
// The drawing takes water's look from the same table (a thin flat film, a pool line that a few mm of water passes, a dark glossy surface).

#ifndef CARD_MATERIAL_H
#define CARD_MATERIAL_H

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
	double stepSeconds;   // one step of the card and of the processor's twin, seconds
	int mostSteps;        // the most steps a frame (a long frame never stalls)
	double spread;        // the share of a difference one pair moves in a step; below 0: the build-up's own (the snow's, from the cell's size)
	double lipHold;       // mm a lip's high cell holds; what is past it falls to the low cell
	double capMm;         // mm a cell holds at most; 0: the build-up's own for each cell (the snow's drifts against a wall)
	float liftCap;        // mm: the most the drawn film stands over its floor (water; 0: the snow's mounds)
	float poolDepth;      // mm: the depth at which the pool line is fully passed (floodSnowSnow.psh PoolOver: 120 for snow)
	bool flux;            // water with momentum: the flux pictures (below); false: the pair rule
	double fluxSpread;    // c: the share of the surface's drop to a neighbour a pipe gets each step
	double damp;          // the share of the last step's outflow a pipe keeps (0 is no momentum)
	double vMaxMms;       // mm a second: friction, the fastest a pipe sends (it sends at most vMax x step / cell of the depth in a step)
	double movingMms;     // mm a second: water running at least this fast (over 1 mm deep) is MOVING, else still
	double foamMms;       // mm a second: from about this speed the water has foam streaks
	double pipeLimit;     // mm: the most the grounds of two cells may differ for water to pass between them, and a lip is only past it; 0: the build-up's own step (the snow's 300)
};

inline AvPxCardMaterialNumbers AvPxCardMaterial_Numbers(int kind)
{
	if (kind == kAvPxCardMaterialWater)
	{
		return { 1.0 / 60.0, 16, 0.2, 0.0, 500.0, 40.0f, 8.0f, true, 0.2, 0.9, 2000.0, 100.0, 1000.0, 1000.0 };
	}

	if (kind == kAvPxCardMaterialWaterPairs)
	{
		return { 1.0 / 60.0, 16, 0.2, 0.0, 500.0, 40.0f, 8.0f, false, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 };   // the pair rule: the control
	}

	return { 1.0 / 30.0, 8, -1.0, 150.0, 0.0, 0.0f, 120.0f, false, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 };   // snow: the steps of 1/30 s, at most 8 a frame, a lip's hold 150 mm (kAvPxSnowLipHold), as before
}

// THE WATER'S FLOW VIEW (asked for in these words, relayed: "I want to see the water flowing texture with no effects"; intent, ours: "The water's own texture flows at the field's speed, with
// nothing else on it."): -dev -rendercardview=flow (winmain.cpp; whole word, anything else leaves the normal view and says so). With water the ground pass is then opaque and draws, wherever the card
// has 0.1 mm or more, one flat blue by the depth with a pattern slid along the flow at the true speed: no light, no fresnel, no gloss, no ripples, no foam; and the little map is bigger. Water
// without the switch, and snow, are as they were.
inline bool &AvPxCardView_Flow()
{
	static bool on = false;
	return on;
}

#endif
