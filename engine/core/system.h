#ifndef _included_system_h_
#define _included_system_h_

/*   AVP

 Project Specific System Equates etc.

*/

/********************* SYSTEM, PLATFORM AND GAME************/

/* redefined as visual studio 2008 uses Yes and No for sourceannotations.h */
#define TRUE  1
#define FALSE 0

#ifdef _DEBUG /* standard compiler command line debugging-ON switch */
	#define debug TRUE
#elif defined(NDEBUG) /* standard compiler command line debugging-OFF switch */
	#define debug FALSE
#else /* default switch */
	#define debug TRUE
#endif

const int kTerminationMarker = -1;



/********************  General *****************************/

#define SupportFPMathsFunctions				TRUE
#define SupportFPSquareRoot					TRUE

#define GlobalScale 1

#define one14 16383

typedef int fixed_t;
#define ONE_FIXED 65536
#define ONE_FIXED_SHIFT 16


/* Offsets from *** int pointer *** for vectors and vertices */

typedef enum {

	ix,
	iy,
	iz

} PTARRAYINDICES;

#define StopCompilationOnMultipleInclusions FALSE
#define UseProjPlatAssert                   TRUE /* assert fired functions are in dxlog.c */


/***************  CAMERA AND VIEW VOL********************/
#define NearZ 	1024
#define FarZ 	ONE_FIXED

#define SupportMultiCamModules	TRUE



/************* Timer and Frame Rate Independence *************/

#define TimerFrame		1000	
#define TimerFrame10	10000
#define NormalFrame ONE_FIXED
#define NormalFrameShift ONE_FIXED_SHIFT


/***************** Angles  and VALUES ******************/

#define deg10 114
#define deg22pt5 256
#define deg45 512
#define deg90 1024
#define deg180 2048
#define deg270 3072
#define deg315 3584
#define deg337pt5 3840
#define deg350 3980
#define deg360 4096
#define wrap360 4095

#define Cosine45 		46341		/* 46340.95001 cosine(45deg)*/
#define DefaultSlope 	46341

#define bigint 1<<30		/*  max int size*/
#define smallint -(bigint)	/* smallest int size*/


/****************** BUFFER SIZES **********************/
#define maxobjects 750
/* The room the display block lists have, for the level editor, which shows a whole level at once (the biggest stock level has 608 modules). The game
   still hands out only maxobjects blocks, as always: DisplayBlocksMost (object.cpp) is maxobjects unless the editor asks for more. */
#define maxdisplayblocks 2048
extern int maxshapes;
#define maxstblocks 1000

// The most points one shape may have: the lists a shape's points are turned, lit and clipped in (RotatedPts and the others sized by this)
// hold this many, and a level file's shape with more is refused (chunk_shape.cpp). The game's own biggest shape has 2,421 points; a
// community map's (FearFactory.rif) has 16,040, so it's 16,384, where it was 10,000. Our bound, chosen 2026-12-12 for R-RIF-2 item 7:
// the five lists take 53 bytes a point, 868 KB in all. (Changed 2026-12-12 for the AvP port.)
#define maxrotpts 16384

//tuning for morph sizes
#define maxmorphPts 1024

#define maxpolys 4000
#define maxpolyptrs maxpolys
#define maxpolypts 9			/* Translates as number of vectors */

#define vsize 3					/* Scale for polygon vertex indices */

#define MaxImages 400

/************** Some Shell and Loading Platform Compiler Options ******************/
#define TestRiffLoaders TRUE
#define LoadingMapsShapesAndTexturesEtc		FALSE


/***************** DRAW SORT *******************/
#define SupportTrackOptimisation			FALSE


/***************** SHAPE DATA DEFINES************/

#define StandardShapeLanguage					TRUE

#define SupportModules 							TRUE
#define IncludeModuleFunctionPrototypes			TRUE


#define SupportMorphing							TRUE
#define LazyEvaluationForMorphing				FALSE


/***************** COLLISION DEFINES*************/
#define StandardStrategyAndCollisions		FALSE
#define IntermediateSSACM	FALSE		/* User preference */



/************** TEXTURE DEFINES*******************/

#define maxTxAnimblocks	100

/* Texture usage of the colour int */

#define TxDefn 16				/* Shift up for texture definition index */
#define TxLocal 0x8000			/* Set bit 15 to signify a local index */
#define ClrTxIndex 0xffff0000	/* AND with this to clear the low 16-bits */
#define ClrTxDefn 0x0000ffff	/* AND with this to clear the high 16-bits */

#endif

