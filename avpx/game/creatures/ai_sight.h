#ifndef AI_SIGHT_H
#define AI_SIGHT_H

#define NPC_MAX_VIEWRANGE (50000)

// Whether the creature sbptr can see the target: 1 if it can, 0 if not. Both have to be in a module. If either is not drawn, the answer is whether the target's module can be seen from the creature's module. Otherwise the target has to be inside the creature's cone of view (a frisbee, a marine or seal, a xenoborg and a sentry gun each have their own; any other kind sees all round), and then nothing may block a line from the creature's eye to the target. viewRange is not used: the range is always NPC_MAX_VIEWRANGE.
extern int NPCCanSeeTarget(STRATEGYBLOCK *sbptr, STRATEGYBLOCK *target, int viewRange);
#endif
