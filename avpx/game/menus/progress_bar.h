
#ifndef _progress_bar_h
#define _progress_bar_h

#define PBAR_HUD_START		0
#define PBAR_LEVEL_START	1000
#define PBAR_NPC_START		3000
#define PBAR_LENGTH			5000

#define PBAR_HUD_INTERVAL	(PBAR_LEVEL_START)
#define PBAR_LEVEL_INTERVAL	(PBAR_NPC_START-PBAR_LEVEL_START)
#define PBAR_NPC_INTERVAL	(PBAR_LENGTH-PBAR_NPC_START)

void Start_Progress_Bar();   // starts the loading screen, with the empty bar and the briefing
void Set_Progress_Bar_Position(int pos);   // moves the loading bar on to pos
void Game_Has_Loaded(void);   // the end of loading: waits for a key, and lets the loading screen go

#endif