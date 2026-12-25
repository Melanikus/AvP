/* kzsort.h: the game's own sort of what is drawn, so that polygons and objects reach a list in the order they have to be drawn in. WITHOUT IT nearer
   polygons could be drawn under farther ones. Defined in kzsort.cpp. READ FIRST: KItem and KObject. */

/* If this is set to a non-zero value then kzsort.c hijacks the pipeline */
#define KZSORT_ON 1

/* maximum number of modules likely to appear on-screen */
#define MAX_NUMBER_OF_VISIBLE_MODULES 400

// KItem: one polygon to draw, and its sort key.
struct KItem
{
	POLYHEADER *PolyPtr;

	int SortKey;
};

// KObject: one object (or module) to draw, its sort key, and whether it is drawn before the level (always 0 in the game now).
struct KObject
{
	DISPLAYBLOCK *DispPtr;

	int SortKey;

	int DrawBeforeEnvironment;
};

/* The level editor shows the whole level at once, so it asks for room for more visible modules than the game's 400 (kzsort.cpp). The game never calls this. */
extern void KRender_AllowManyModules(bool on);

/* render with new z-sort */
extern void KRenderItems(VIEWDESCRIPTORBLOCK *VDBPtr);

/* generic item shape function */
extern void KShapeItemsInstr(SHAPEINSTR *shapeinstrptr);
// OutputKItem: declared only: nothing defines or reads it.
extern void OutputKItem(int *shapeitemptr);

// RenderThisDisplayblock: adds one object to the frame (kzsort.cpp).
extern void RenderThisDisplayblock(DISPLAYBLOCK *dbPtr);