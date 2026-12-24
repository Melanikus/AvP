// snow_card.h: whether the snow builds up on the card, and whether the little snow map is shown, chosen in one place.
//
// WHAT IT IS FOR. With the card on, the snow's build-up (it falls, it spreads, it falls off the lips) is stepped on the graphics card, by passes over
// pictures a texel a cell (avpx/renderer/shared/snow_card_draw.cpp), from what the build-up sends once a level (AvPxBuildUpCard,
// avpx_weather_buildup.h) and the steps it counts each frame. Nothing is read back from the card. The processor's own steps still run beside it, as the
// reference: a small view in the screen's corner shows the card's snow, and in a colour where it and the processor's differ (a difference is a bug,
// seen). -dev -rendersnowcard starts with it on (winmain.cpp); off, the snow is exactly as before. One place for the two switches, so the launch
// words, the build-up and the drawing cannot disagree.

#ifndef SNOW_CARD_H
#define SNOW_CARD_H

// Whether the snow's build-up is also stepped on the card. A reference to a static that starts false; set once at launch by winmain.cpp, read by the
// build-up and the card's drawing.
inline bool &AvPxSnowCard_On()
{
	static bool on = false;
	return on;
}

// THE LITTLE MAP: the level's snow from above in the screen's top-left corner, grey by depth, the player's place a yellow dot, and the trails' window
// under it. -dev -rendersnowmap shows it (and -rendersnowcard does too, with the card's check in it: red where the card has more than the processor, blue
// where less). Without the card it shows the processor's snow. A reference to a static that starts false, read by snow_card_draw.cpp.
inline bool &AvPxSnowMap_On()
{
	static bool on = false;
	return on;
}

#endif
