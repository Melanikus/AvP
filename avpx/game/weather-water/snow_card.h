// snow_card.h: WHETHER THE SNOW BUILDS UP ON THE CARD, chosen in one place. Written 2026-12-22 for the AvP port (the rain and snow proof of concept).
//
// Asked for in these words: "I want our vertex shader to be a vertex shader and do all this stuff on GPU and we just send data to update and never
// download back". With it on, the snow's build-up (it falls, it spreads, it falls off the lips) is stepped on the card, by passes over pictures a texel a
// cell (avpx/renderer/shared/snow_card_draw.cpp), from what the build-up sends once a level (AvPxBuildUpCard, avpx_weather_buildup.h) and the steps it
// counts each frame. Nothing comes back from the card. The processor's own steps still run beside it, as the reference: a small view in the screen's
// corner shows the card's snow, and in a colour where it and the processor's differ (a difference is a bug, seen).
// -dev -rendersnowcard starts with it on (winmain.cpp); off, the snow is exactly as before.

#ifndef SNOW_CARD_H
#define SNOW_CARD_H

inline bool &AvPxSnowCard_On()
{
	static bool on = false;
	return on;
}

#endif
