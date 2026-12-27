#ifndef _hudgfx_h
#define _hudgfx_h
/*KJL*********************************************************************************************
* HUDGFX.H                                                                                       *
*                                                                                                *
* Contains the enumerations and structures that are used in DDPLAT.CPP to draw the HUD graphics. *
*********************************************************************************************KJL*/


/*KJL****************************************************************************************
* 										D E F I N E S 										*
****************************************************************************************KJL*/

/* fonts used in HUD */
enum HUD_FONT
{
    MARINE_HUD_FONT_BLUE,
    MARINE_HUD_FONT_RED,
	MARINE_HUD_FONT_MT_SMALL,
	MARINE_HUD_FONT_MT_BIG,

	ALIEN_HUD_FONT,

	NUM_HUD_FONTS
};
/* DD Surfaces */
enum MARINE_HUD_GFX
{
    MARINE_HUD_GFX_MOTIONTRACKERBLIP,
    MARINE_HUD_GFX_NUMERALS,
    MARINE_HUD_GFX_GUNSIGHTS,
	MARINE_HUD_GFX_TRACKERFONT,
	MARINE_HUD_GFX_BLUEBAR,
    NO_OF_MARINE_HUD_GFX
};

// The pictures of the Predator's HUD: the top, the bottom, the numbers and the symbols, and the number of them.
enum PREDATOR_HUD_GFX
{
	PREDATOR_HUD_GFX_TOP,
	PREDATOR_HUD_GFX_BOTTOM,
	PREDATOR_HUD_GFX_NUMBERS,
	PREDATOR_HUD_GFX_SYMBOLS,
	NO_OF_PREDATOR_HUD_GFX
};

// The pictures of the alien's HUD: the bottom, left, right and top borders and the numbers, and the number of them.
enum ALIEN_HUD_GFX
{
	ALIEN_HUD_GFX_BOTTOM,
	ALIEN_HUD_GFX_LEFT,
	ALIEN_HUD_GFX_RIGHT,
	ALIEN_HUD_GFX_TOP,
	ALIEN_HUD_GFX_NUMBERS,
	NO_OF_ALIEN_HUD_GFX
};

// The resolutions the HUD's pictures come in: low, medium and high.
enum HUD_RES_ID
{
	HUD_RES_LO,
	HUD_RES_MED,
	HUD_RES_HI,
};
/*KJL****************************************************************************************
* 									 S T R U C T U R E S									*
****************************************************************************************KJL*/

/* description of a digit appearing on the HUD */
struct DigitPropertiesTag
{
	int	X;
    int	Y;
   	int	Font;
};

/* info about a particular frame */
struct FrameInfoTag
{
	int	X;			   /* centre X coord of frame */
    int	Y;			   /* bottom Y of frame */
   	char *FilenamePtr; /* filename of graphic */
};

// Where one font's characters are in its picture: the offset of the first, and the height and width of each.
struct HUDFontDescTag
{
	int XOffset;
	int Height;
	int Width;
};

// Where one little M of the motion tracker's picture is: the part of the picture it is cut from (top, left, width, height) and the place it is drawn at (X and Y).
struct LittleMDescTag
{
	int SourceTop;
	int SourceLeft;
	int Width;
	int Height;
	int X;
	int Y;
};

#endif
