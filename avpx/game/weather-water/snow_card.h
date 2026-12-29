// snow_card.h: WHETHER THE SNOW BUILDS UP ON THE CARD, chosen in one place. Written 2026-12-22 for the AvP port (the rain and snow proof of concept).
//
// THE WANT: the build-up done on the graphics card, where data is only sent up and never read back. With it on, the snow's build-up (it falls, it spreads, it falls off the lips) is stepped on the card, by passes over pictures a texel a
// cell (avpx/renderer/shared/snow_card_draw.cpp), from what the build-up sends once a level (AvPxBuildUpCard, avpx_weather_buildup.h) and the steps it
// counts each frame. Nothing comes back from the card. The processor's own steps still run beside it, as the reference: a small view in the screen's
// corner shows the card's snow, and in a colour where it and the processor's differ (a difference is a bug, seen).
// ON BY DEFAULT since 2026-12-27, with the cut (snow_cover.h: the cut's ground reads the card's pictures); -dev -rendersnowcover=map or =stencil put both off, and -dev -rendersnowcard
// puts it on again with the little map (winmain.cpp). A level with no weather has no build-up to send up, so nothing of the card runs for it.

#ifndef SNOW_CARD_H
#define SNOW_CARD_H

inline bool &AvPxSnowCard_On()
{
	static bool on = true;
	return on;
}

// THE LITTLE MAP: the level's snow from above in the screen's top-left
// corner, grey by depth, the player's place a yellow dot, and the trails' window under it. -dev -rendersnowmap shows it (and -rendersnowcard does too,
// with the card's check in it: red where the card has more than the processor, blue where less). Without the card it shows the processor's snow.
inline bool &AvPxSnowMap_On()
{
	static bool on = false;
	return on;
}

#endif
