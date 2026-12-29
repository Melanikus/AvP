/* KJL 12:15:10 8/23/97 - extents.h
 *
 * This file contains the collision extents
 * structures for the game characters.
 *
 */

// The kinds of creature that have a body size for bumping into things: an index into CollisionExtents, ending with the number of kinds.
enum COLLISION_EXTENTS_ID
{
	CE_MARINE,

	CE_PREDATOR,
	
	CE_ALIEN,

	CE_XENOBORG,
	
	CE_PREDATORALIEN,
	
	CE_FACEHUGGER,

	CE_QUEEN,

	CE_CORPSE,

	MAX_NO_OF_COLLISION_EXTENTS
};


// The size of one creature's body for collisions: the radius it takes up on the floor, and its height in the game's up-is-negative units: where its feet are (Bottom), and where the top of its head is when it stands and when it crouches.
typedef struct
{
	/* radius of shape in XZ plane */
	int CollisionRadius;

	/* height extents */
	int Bottom; /* ie. max Y of the shape */

	int StandingTop;
	int CrouchingTop;

} COLLISION_EXTENTS;


// The body size of each kind of creature, indexed by COLLISION_EXTENTS_ID.
extern COLLISION_EXTENTS CollisionExtents[];
