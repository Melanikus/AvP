
#ifndef _bhdummy_h_
	#define _bhdummy_h_ 1

	#include "bh_ais.h"

	// The data of a dummy: which kind of player it looks like (PlayerType), the incident flag and timer (the flag is set for one frame each time a random timer runs out), and its model.
	typedef struct dummyStatusBlock 
	{
		I_PLAYER_TYPE PlayerType;
		int incidentFlag;
		int incidentTimer;
		HMODELCONTROLLER HModelController;
	} DUMMY_STATUS_BLOCK;


	// Makes the dummy drawn: a display block is made for it through a module object with its shape, put at its place and turn, with its model and a velocity of 0, and sized for collisions like a marine (CollisionExtents, CE_MARINE: the crouching height, down to the feet, and a radius of 1000 for being seen). If no display block can be made it stays far.
	extern void MakeDummyNear(STRATEGYBLOCK *sbPtr);
	// Takes the dummy's display block away, so it is no longer drawn, and sets its velocity to 0.
	extern void MakeDummyFar(STRATEGYBLOCK *sbPtr);
	// Runs the dummy each frame, near or far alike: with no module it destroys itself; unless it looks like an alien it leaves marine scent in its AI module (AddMarinePheromones); and it sets its incident flag for one frame each time its timer, which starts at 32767 plus a random amount up to 65535 each time, runs out.
	extern void DummyBehaviour(STRATEGYBLOCK *sbPtr);

#endif
