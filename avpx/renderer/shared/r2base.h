/*
	
	r2base.h: positions, sizes and rectangles of the screen, in whole pixels (the game's 2d drawing uses them for the menus and the panels).
	WITHOUT IT the game's 2d drawing would have no way to say where a picture goes. READ FIRST: r2pos, r2size, then r2rect.


	Created 13/11/97 by David Malcolm

	"R2" is a proposed 2d-rendering interface; this
	is the base header for it
	
*/

#ifndef _r2base
#define _r2base 1

/* Version settings *****************************************************/
	#define UseTemplates	FALSE

/* Constants  ***********************************************************/

/* Macros ***************************************************************/

/* Type definitions *****************************************************/
	struct r2pos
	{
		int x;
		int y;

		#ifdef __cplusplus
		static const r2pos Origin;
			// always (0,0)

		// Construction
		r2pos() : x(0), y(0)
		{
			// empty
		}
		// A position with the two numbers given
		r2pos(int x_new,int y_new) : x(x_new), y(y_new)
		{
			// empty
		}

		// True when the position is (0, 0)
		int bIsOrigin(void) const;

		friend r2pos operator+ ( const r2pos& R2Pos_1, const r2pos& R2Pos_2	);
		void operator+= ( const r2pos& R2Pos );
			// standard vector arithmetic

		// The position scaled by a 16:16 fixed-point factor (a position in 16:16 too)
		r2pos FixP_Scale
		(
			int FixP_ScaleFactor
		) const;
			// assumes the position to be in 16:16 fixed point,
			// returns the position scaled by the fixed pt factor

		// A cheap estimate of the length of a position held in 16:16 fixed point: x and y added, with the bigger one counted twice more (the Foley and van Dam way)
		int ApproxMagnitude(void) const;
			// assumes the position to be in 16:16 fixed point

		#endif // __cplusplus		
	}; // suggested naming convention: "R2Pos"
	
	#ifdef __cplusplus
		// Inline methods:
		inline int r2pos::bIsOrigin(void) const
		{
			if (x==0)
			{
				if (y==0)
				{
					return TRUE;
				}
			}
			return FALSE;
		}

		// Adds a position to this one, number by number
		inline void r2pos::operator+=
		(
			const r2pos& R2Pos
		)
		{
			x += R2Pos . x;
			y += R2Pos . y;
		}

		// The cheap length estimate, written out: the two numbers' sizes added, plus twice the bigger
		inline int r2pos::ApproxMagnitude(void) const
		{
			// assumes the position to be in 16:16 fixed point
			// based around the Foley+vanDam 2d distance function
			int xAbs = (x>0) ? x : -x;
			int yAbs = (y>0) ? y : -y;

			int xyMax = (xAbs > yAbs) ? xAbs : yAbs;

			return (xAbs + yAbs + (xyMax * 2));
		}
	#endif /* __cplusplus */


	#if UseTemplates
		#ifdef __cplusplus
		// C++ implementation:
		// 		r2size defined from a template
		template <class ValType> struct size2d
		{
			ValType w;
			ValType h;

		// Construction:
			size2d() : w(0), h(0)
			{
				// empty
			}

			// A size with the width and height given
			size2d(ValType w_new,ValType h_new) : w(w_new), h(h_new)
			{
				// empty
			}

		// Method declarations:
			int bHasArea(void);
				// Does this size have non-zero area?:

			// This size becomes what two sizes stacked one above the other need: the heights added, the wider width
			void VCompose(const size2d& Size2D_Other );
			// This size becomes what two sizes side by side need: the widths added, the taller height
			void HCompose(const size2d& Size2D_Other );
				// update size to the size necessary for composing
				// this and another size either vertically or horizontally


		// Inline methods:
			int bHasArea(void)
			{
				// Does this size have non-zero area?:
				if (w<=0)
				{
					return FALSE;
				}
				if (h<=0)
				{
					return FALSE;
				}
				return TRUE;
			}
			// Stacked one above the other: the heights added, the wider width
			void VCompose(const size2d& Size2D_Other )
			{
				// sum of heights; greater of widths
				
				h += Size2D_Other . h;

				if (w < Size2D_Other . w)
				{
					w = Size2D_Other . w;
				}
			}
			// Side by side: the widths added, the taller height
			void HCompose(const size2d& Size2D_Other )
			{
				// sum of widths; greater of heights
				w += Size2D_Other . w;

				if (h < Size2D_Other . h)
				{
					h = Size2D_Other . h;
				}
			}

		};  // Suggested naming convention: "Size2D"
		
		typedef size2d<int> r2size; // suggested naming convention: "R2Size"
		#else
		/* C implementation: r2size defined as a simple struct: */

		// A size in plain C: a width and a height
		struct r2size
		{
			int w;
			int h;
		}; /* suggested naming convention: "R2Size" */

		#endif	// __cplusplus
	#else	// UseTemplates
	// A size: a width and a height, and (in C++) what to do with them
	struct r2size
	{
		int w;
		int h;

	#ifdef __cplusplus
	// Construction:
		r2size() : w(0), h(0)
		{
			// empty
		}

		// A size with the width and height given
		r2size(int w_new,int h_new) : w(w_new), h(h_new)
		{
			// empty
		}

	// Method declarations:
		int bHasArea(void);
			// Does this size have non-zero area?:

		// This size becomes what two sizes stacked one above the other need: the heights added, the wider width
		void VCompose(const r2size& R2Size_Other );
		// This size becomes what two sizes side by side need: the widths added, the taller height
		void HCompose(const r2size& R2Size_Other );
			// update size to the size necessary for composing
			// this and another size either vertically or horizontally

	#endif // __cplusplus

	};  // Suggested naming convention: "Size2D"

	#ifdef __cplusplus
	// Inline methods:
		inline int r2size::bHasArea(void)
		{
			// Does this size have non-zero area?:
			if (w<=0)
			{
				return FALSE;
			}
			if (h<=0)
			{
				return FALSE;
			}
			return TRUE;
		}
		// The heights added, the wider width
		inline void r2size::VCompose(const r2size& R2Size_Other )
		{
			// sum of heights; greater of widths
			
			h += R2Size_Other . h;

			if (w < R2Size_Other . w)
			{
				w = R2Size_Other . w;
			}
		}
		// The widths added, the taller height
		inline void r2size::HCompose(const r2size& R2Size_Other )
		{
			// sum of widths; greater of heights
			w += R2Size_Other . w;

			if (h < R2Size_Other . h)
			{
				h = R2Size_Other . h;
			}
		}
	#endif /* __cplusplus */
		
	#endif	// UseTemplates

	// A rectangle: its first corner (x0, y0) is inside it and its second corner (x1, y1) is just outside, as Windows does it. One whose second corner is level with or before the first has no area.
	struct r2rect
	{
		int x0;
		int y0;
		int x1;
		int y1;

		// Rectangle defined in the "Windows" fashion
		// i.e. first coord is top-left of rectangle and inside it
		// second coord is bottom-right of rectange and immediately
		// outside it.  If the second coord is co-incident with the first
		// or to the left or above, then the rectangle has zero area; no
		// points are within it

	#ifdef __cplusplus
	// Friends:
		friend void R2BASE_ScreenModeChange_Cleanup(void);
			// allowed to update the internal record of the dimensions of the physical screen

	// Construction:
		r2rect(int x0_new,int y0_new,int x1_new,int y1_new) :
			x0(x0_new),
			y0(y0_new),
			x1(x1_new),
			y1(y1_new)
		{
			// empty
		}

		// A rectangle from its first corner and its size
		r2rect(int x0_new,int y0_new, r2size R2Size) :
			x0(x0_new),
			y0(y0_new),
			x1(x0_new + R2Size . w),
			y1(y0_new + R2Size . h)
		{
			// empty
		}

		// A rectangle from its first corner as a position and its size
		r2rect(struct r2pos R2Pos, r2size R2Size) :
			x0(R2Pos . x),
			y0(R2Pos . y),
			x1(R2Pos . x + R2Size . w),
			y1(R2Pos . y + R2Size . h)
		{
			// empty
		}

		// A rectangle from its first corner as a position, and its width and height
		r2rect(struct r2pos R2Pos, int W,int H) :
			x0(R2Pos . x),
			y0(R2Pos . y),
			x1(R2Pos . x + W),
			y1(R2Pos . y + H)
		{
			// empty
		}

		// Method declarations:
		int bHasArea(void) const;
		struct r2pos GetPos(void) const;
		// The rectangle's size
		r2size GetSize(void) const;
		// The rectangle's width
		int Width(void) const;
		// The rectangle's height
		int Height(void) const;
		// Moves the second corner so the rectangle is this wide
		void SetWidth(int w_New);
		// Moves the second corner so the rectangle is this high
		void SetHeight(int h_New);
		// True when the point is inside the rectangle (the first corner counts, the second does not)
		int bWithin( const struct r2pos& R2Pos ) const;
			// is point inside this rect

		// True when this rectangle lies wholly inside the other
		int bFitsIn( const struct r2rect& R2Rect ) const;
			// is this rect fully inside ?

		// True when the two rectangles share any area
		int bOverlap( const struct r2rect& R2Rect_ToTest ) const;
		// Cuts the given rectangle to lie inside this one, in place
		void Clip( struct r2rect& R2Rect_ToClip ) const;
		// Cuts a rectangle to lie inside this one, and gives the answer in a second one
		void Clip(const struct r2rect& R2Rect_In, struct r2rect& R2Rect_Out ) const;
		// Read-only access to the rectangle that is the physical screen
		static const r2rect& PhysicalScreen(void);
			// for read-only access to the dimensions of the physical screen

		// True when the rectangle is well formed and inside the physical screen; for asserting in a drawing routine
		int bValidPhys(void) const;
			// is this a valid rect within the physical screen?
			// useful for asserting in a rendering routine

		// Access to 9 "interesting" positions in the rectangle:
		// top-left, top-middle, etc...
		r2pos Hotspot_TL(void) const;
		// The position in the middle of the top edge
		r2pos Hotspot_TM(void) const;
		// The position at the top right: the last pixel of the top edge
		r2pos Hotspot_TR(void) const;
		// The position in the middle of the left edge
		r2pos Hotspot_ML(void) const;
		// The position in the middle of the rectangle
		r2pos Hotspot_MM(void) const;
		// The position in the middle of the right edge
		r2pos Hotspot_MR(void) const;
		// The position at the bottom left
		r2pos Hotspot_BL(void) const;
		// The position in the middle of the bottom edge
		r2pos Hotspot_BM(void) const;
		// The position at the bottom right
		r2pos Hotspot_BR(void) const;

		// The position of the middle of the rectangle
		r2pos Centre(void) const { return Hotspot_MM(); }

		// The rectangle of the given size centred in this one, with its top left corner
		r2pos CentredWithSize_TL( r2size R2Size_In ) const;
			// finds location for top left of a rect with the given size so that
			// it gets centred on this rect

	// Rendering:
		void AlphaFill
		(
			unsigned char R,
			unsigned char G,
			unsigned char B,
			unsigned char translucency
		) const;


	private:
		static r2rect R2Rect_PhysicalScreen;

	#endif // __cplusplus
	}; // suggested naming convention: "R2Rect"
	
	#ifdef __cplusplus
	// Inline methods:
		inline int r2rect::bHasArea(void) const
		{
			if (x1<=x0)
			{
				return FALSE;
			}
			if (y1<=y0)
			{
				return FALSE;
			}
			return TRUE;
		}
		// The first corner as a position
		inline struct r2pos r2rect::GetPos(void) const
		{
			return r2pos(x0,y0);
		}
		// The size of the rectangle
		inline r2size r2rect::GetSize(void) const
		{
			return r2size(x1-x0,y1-y0);
		}
		// The width: the second corner's x less the first's
		inline int r2rect::Width(void) const
		{
			return x1-x0;
		}
		// The height: the second corner's y less the first's
		inline int r2rect::Height(void) const
		{
			return y1-y0;
		}
		// Moves the second corner so the rectangle is this wide
		inline void r2rect::SetWidth(int w_New)
		{
			x1 = x0 + w_New;
		}
		// Moves the second corner so the rectangle is this high
		inline void r2rect::SetHeight(int h_New)
		{
			y1 = y0 + h_New;
		}
		// True when the point is at or after the first corner and before the second
		inline int r2rect::bWithin( const struct r2pos& R2Pos ) const
		{
			if
			(
				R2Pos . x < x0
			)
			{
				return FALSE;
			}
			if
			(
				R2Pos . y < y0
			)
			{
				return FALSE;
			}
			if
			(
				R2Pos . x >= x1
			)
			{
				return FALSE;
			}
			if
			(
				R2Pos . y >= y1
			)
			{
				return FALSE;
			}
			return TRUE;
		}
		// True when this rectangle is not out past any side of the other
		inline int r2rect::bFitsIn( const struct r2rect& R2Rect ) const
		{
			if ( x0 < R2Rect . x0)
			{
				return FALSE;
			}
			if ( y0 < R2Rect . y0)
			{
				return FALSE;
			}
			if ( x1 > R2Rect . x1)
			{
				return FALSE;
			}
			if ( y1 > R2Rect . y1)
			{
				return FALSE;
			}
			return TRUE;
		}
		// True when the two rectangles share any area (touching edges do not count)
		inline int r2rect::bOverlap( const struct r2rect& R2Rect_ToTest ) const
		{
			if ( x0 >= R2Rect_ToTest . x1 )
			{
				return FALSE;
			}
			if ( y0 >= R2Rect_ToTest . y1 )
			{
				return FALSE;
			}
			if ( x1 <= R2Rect_ToTest . x0 )
			{
				return FALSE;
			}
			if ( y1 <= R2Rect_ToTest . y0 )
			{
				return FALSE;
			}
			return TRUE;
		}
		// Cuts the rectangle given to lie inside this one, in place
		inline void r2rect::Clip( struct r2rect& R2Rect_ToClip ) const
		{
			if ( R2Rect_ToClip . x0 < x0)
			{
				R2Rect_ToClip . x0 = x0;
			}
			if ( R2Rect_ToClip . y0 < y0)
			{
				R2Rect_ToClip . y0 = y0;
			}
			if ( R2Rect_ToClip . x1 >= x1)
			{
				R2Rect_ToClip . x1 = x1;
			}
			if ( R2Rect_ToClip . y1 >= y1)
			{
				R2Rect_ToClip . y1 = y1;
			}
		}

		inline /*static*/ const r2rect& r2rect::PhysicalScreen(void)
		{
			return R2Rect_PhysicalScreen;
		}
		// True when the rectangle is not before the screen's origin, not past its far corner, and its second corner is not before its first
		inline int r2rect::bValidPhys(void) const
		{
			// is this a valid rect within the physical screen?
			// useful for asserting in a rendering routine
			if ( x0 < 0 )
			{
				return FALSE;
			}
			if ( y0 < 0 )
			{
				return FALSE;
			}
			if ( x1 > R2Rect_PhysicalScreen . x1 )
			{
				return FALSE;
			}
			if ( y1 > R2Rect_PhysicalScreen . y1 )
			{
				return FALSE;
			}
			// Check for well-formedness:
			if ( x0 > x1 )
			{
				return FALSE;
			}
			if ( y0 > y1 )
			{
				return FALSE;
			}

			return TRUE;
		}
		// The position at the top left (the first corner)
		inline r2pos r2rect::Hotspot_TL(void) const
		{
			return r2pos
			(				
				x0,
				y0
			);
		}
		// The position in the middle of the top edge
		inline r2pos r2rect::Hotspot_TM(void) const
		{
			return r2pos
			(
				(x0+x1)/2,
				y0
			);
		}
		// The position at the top right: the last pixel of the top edge
		inline r2pos r2rect::Hotspot_TR(void) const
		{
			return r2pos
			(
				(x1-1),
				y0
			);
		}
		// The position in the middle of the left edge
		inline r2pos r2rect::Hotspot_ML(void) const
		{
			return r2pos
			(
				x0,
				(y0+y1)/2
			);
		}
		// The position in the middle of the rectangle
		inline r2pos r2rect::Hotspot_MM(void) const
		{
			return r2pos
			(
				(x0+x1)/2,
				(y0+y1)/2
			);
		}
		// The position in the middle of the right edge
		inline r2pos r2rect::Hotspot_MR(void) const
		{
			return r2pos
			(
				(x1-1),
				(y0+y1)/2
			);
		}
		// The position at the bottom left
		inline r2pos r2rect::Hotspot_BL(void) const
		{
			return r2pos
			(
				x0,
				(y1-1)
			);
		}
		// The position in the middle of the bottom edge
		inline r2pos r2rect::Hotspot_BM(void) const
		{
			return r2pos
			(
				(x0+x1)/2,
				(y1-1)
			);
		}
		// The position at the bottom right
		inline r2pos r2rect::Hotspot_BR(void) const
		{
			return r2pos
			(
				(x1-1),
				(y1-1)
			);
		}

		// The rectangle of the given size centred in this one, as its top left corner
		inline r2pos r2rect::CentredWithSize_TL( r2size R2Size_In ) const
		{
			return r2pos
			(
				x0+((Width() - R2Size_In . w)/2),
				y0+((Height() - R2Size_In . h)/2)
			);
		}
	#endif /* __cplusplus */

/* Exported globals *****************************************************/

/* Function prototypes **************************************************/
	extern void R2BASE_ScreenModeChange_Setup(void);
	// Sets the screen record to the game's screen size after a screen mode change; defined in r2base.cpp
	extern void R2BASE_ScreenModeChange_Cleanup(void);


/* End of the header ****************************************************/

#endif
