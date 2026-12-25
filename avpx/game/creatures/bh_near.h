
// Runs a drawn alien each frame: its velocity is set to 0 and the function for its state is run (wait, approach, jump, hunt, wander, retreat, attack, pounce, avoidance, dying, dormant, awakening or taunting; see AlienBhState). An alien that is following a way across the walls and ceilings (AlienWays) is kept on it for a frame in which its state did not ask. When the hive debugging switch is on, text about the alien is shown.
extern void NearAlienBehaviour(STRATEGYBLOCK *sbPtr);
