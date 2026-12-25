#ifndef AVP_INTRO_H
#define AVP_INTRO_H

void PlayMenuMusic(void);   // Defined in menus.cpp: does nothing (the music's own thread does the work)
void PlayIntroSequence(void);   // the intro, once after WeWantAnIntro; otherwise only the menus' music starts
void WeWantAnIntro(void);   // asks for the intro the next time the menus start

#endif

