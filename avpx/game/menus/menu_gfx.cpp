// AvP port by Barry Duncan.
// Modified 2026-11-03 by Melanikus for the AvP port:
//   the small font's letter widths are looked up with an unsigned byte, so it no longer matters how the compiler
//   treats a plain char; the wrapped text function stops counting a word's width at a limit, so a huge word in a
//   file cannot make the sum overflow; the size of the menu font picture is checked before it is used, and its
//   memory is given back afterwards; the menu font's letter widths are looked up with an unsigned byte too
// Modified 2026-11-05 by Melanikus for the AvP port:
//   a font picture too small to hold its letters is refused before they're read, and its letters then all get one width, so that text doesn't pile up on one spot;
//   each row is found from the picture's real row length
//   the menus get a fresh allowance for their pictures, whatever the last level spent; and the font's texture number goes
//   back to the missing one when the font is released or can't be read, so it can't name someone else's picture
#include "3dc.h"
#include "inline.h"
#include "string_table.hpp"
#include "chunk_textures.h"
#include "hud_layout.h"
#include "font_checks.h"
#define UseLocalAssert TRUE
#include "ourasert.h"
#include "renderer.h"
#include "console.h"
#include "TextureManager.h"
#include "Fonts.h"
#include "menus.h"
#include <assert.h>
#include "RimLoader.h"

void D3D_Rectangle(int x0, int y0, int x1, int y1, int r, int g, int b, int a);   // a plain rectangle on the screen, in a colour and as see-through as a (the HUD)
extern void DrawMenuTextGlow(uint32_t topLeftX, uint32_t topLeftY, uint32_t size, uint32_t alpha);   // the glow behind a menu's text: its left end, its middle stretched size times, and its right end

extern void D3D_RenderHUDString(char *stringPtr,int x,int y,int colour);   // a line of text in the HUD's font from (x, y), letter by letter, by the widths of AAFontWidths; nothing for no text
static void LoadMenuFont(void);   // loads the menus' big font from graphics/Menus/IntroFont.RIM
extern int RenderSmallFontString(char *textPtr,int sx,int sy,int alpha, int red, int green, int blue);   // draws a text in the small font from sx, sy in the colour given; gives where it ends (defined further down)
/*static*/ void CalculateWidthsOfAAFont();
extern bool IsDemoVersion();   // whether the game found is one of the demos

texID_t AVPMENUGFX_CLOUDY;   // the cloudy picture (graphics/Menus/fractal.RIM), a second texture the renderer draws with
//texID_t AVPMENUGFX_SMALL_FONT;
texID_t AVPMENUGFX_COPYRIGHT_SCREEN;   // the copyright screen (graphics/Menus/Copyright.RIM)

texID_t AVPMENUGFX_PRESENTS;   // the screen naming the publisher and the developer (graphics/Menus/FIandRD.RIM)
texID_t AVPMENUGFX_AREBELLIONGAME;   // the presents screen (graphics/Menus/presents.RIM)
texID_t AVPMENUGFX_ALIENSVPREDATOR;   // the game's title (graphics/Menus/AliensVPredator.RIM)

texID_t AVPMENUGFX_SLIDERBAR;   // a slider's bar (graphics/Menus/SliderBar.RIM, loaded by winmain.cpp)
texID_t AVPMENUGFX_SLIDER;   // a slider's knob (graphics/Menus/Slider.RIM, loaded by winmain.cpp)

texID_t AVPMENUGFX_BACKDROP;   // the starfield behind the menus (graphics/Menus/Starfield.RIM)
texID_t AVPMENUGFX_ALIENS_LOGO;   // the Aliens logo (graphics/Menus/aliens.RIM)
texID_t AVPMENUGFX_ALIEN_LOGO;   // the alien's logo (graphics/Menus/Alien.RIM)
texID_t AVPMENUGFX_MARINE_LOGO;   // the marine's logo (graphics/Menus/Marine.RIM)
texID_t AVPMENUGFX_PREDATOR_LOGO;   // the predator's logo (graphics/Menus/Predator.RIM)

texID_t AVPMENUGFX_GLOWY_LEFT;   // the left end of the glow drawn behind menu text (graphics/Menus/glowy_left.RIM)
texID_t AVPMENUGFX_GLOWY_MIDDLE;   // the middle of the glow drawn behind menu text (graphics/Menus/glowy_middle.RIM)
texID_t AVPMENUGFX_GLOWY_RIGHT;   // the right end of the glow drawn behind menu text (graphics/Menus/glowy_right.RIM)

texID_t AVPMENUGFX_MARINE_EPISODE1;   // the picture of the marine's level 1 (graphics/Menus/MarineEpisode1.RIM)
texID_t AVPMENUGFX_MARINE_EPISODE2;   // the picture of the marine's level 2 (graphics/Menus/MarineEpisode2.RIM)
texID_t AVPMENUGFX_MARINE_EPISODE3;   // the picture of the marine's level 3 (graphics/Menus/MarineEpisode3.RIM)
texID_t AVPMENUGFX_MARINE_EPISODE4;   // the picture of the marine's level 4 (graphics/Menus/MarineEpisode4.RIM)
texID_t AVPMENUGFX_MARINE_EPISODE5;   // the picture of the marine's level 5 (graphics/Menus/MarineEpisode5.RIM)
texID_t AVPMENUGFX_MARINE_EPISODE6;   // the picture of the marine's level 6 (graphics/Menus/MarineEpisode6.RIM)

texID_t AVPMENUGFX_MARINE_EPISODE7;   // the picture of the marine's level 7, a bonus level (graphics/Menus/bonus.RIM)
texID_t AVPMENUGFX_MARINE_EPISODE8;   // the picture of the marine's level 8, a bonus level (graphics/Menus/bonus.RIM)
texID_t AVPMENUGFX_MARINE_EPISODE9;   // the picture of the marine's level 9, a bonus level (graphics/Menus/bonus.RIM)
texID_t AVPMENUGFX_MARINE_EPISODE10;   // the picture of the marine's level 10, a bonus level (graphics/Menus/bonus.RIM)
texID_t AVPMENUGFX_MARINE_EPISODE11;   // the picture of the marine's level 11, a bonus level (graphics/Menus/bonus.RIM)

texID_t AVPMENUGFX_PREDATOR_EPISODE1;   // the picture of the predator's level 1 (graphics/Menus/PredatorEpisode1.RIM)
texID_t AVPMENUGFX_PREDATOR_EPISODE2;   // the picture of the predator's level 2 (graphics/Menus/PredatorEpisode2.RIM)
texID_t AVPMENUGFX_PREDATOR_EPISODE3;   // the picture of the predator's level 3 (graphics/Menus/PredatorEpisode3.RIM)
texID_t AVPMENUGFX_PREDATOR_EPISODE4;   // the picture of the predator's level 4 (graphics/Menus/PredatorEpisode4.RIM)
texID_t AVPMENUGFX_PREDATOR_EPISODE5;   // the picture of the predator's level 5 (graphics/Menus/PredatorEpisode5.RIM)
texID_t AVPMENUGFX_PREDATOR_EPISODE6;   // the picture of the predator's level 6 (graphics/Menus/PredatorEpisode5.RIM)

texID_t AVPMENUGFX_PREDATOR_EPISODE7;   // the picture of the predator's level 7, a bonus level (graphics/Menus/bonus.RIM)
texID_t AVPMENUGFX_PREDATOR_EPISODE8;   // the picture of the predator's level 8, a bonus level (graphics/Menus/bonus.RIM)
texID_t AVPMENUGFX_PREDATOR_EPISODE9;   // the picture of the predator's level 9, a bonus level (graphics/Menus/bonus.RIM)
texID_t AVPMENUGFX_PREDATOR_EPISODE10;   // the picture of the predator's level 10, a bonus level (graphics/Menus/bonus.RIM)
texID_t AVPMENUGFX_PREDATOR_EPISODE11;   // the picture of the predator's level 11, a bonus level (graphics/Menus/bonus.RIM)

texID_t AVPMENUGFX_ALIEN_EPISODE1;   // the picture of the alien's level 1 (graphics/Menus/AlienEpisode2.RIM)
texID_t AVPMENUGFX_ALIEN_EPISODE2;   // the picture of the alien's level 2 (graphics/Menus/AlienEpisode4.RIM)
texID_t AVPMENUGFX_ALIEN_EPISODE3;   // the picture of the alien's level 3 (graphics/Menus/AlienEpisode1.RIM)
texID_t AVPMENUGFX_ALIEN_EPISODE4;   // the picture of the alien's level 4 (graphics/Menus/AlienEpisode3.RIM)
texID_t AVPMENUGFX_ALIEN_EPISODE5;   // the picture of the alien's level 5 (graphics/Menus/AlienEpisode5.RIM)
texID_t AVPMENUGFX_ALIEN_EPISODE6;   // the picture of the alien's level 6, a bonus level (graphics/Menus/bonus.RIM)
texID_t AVPMENUGFX_ALIEN_EPISODE7;   // the picture of the alien's level 7, a bonus level (graphics/Menus/bonus.RIM)
texID_t AVPMENUGFX_ALIEN_EPISODE8;   // the picture of the alien's level 8, a bonus level (graphics/Menus/bonus.RIM)
texID_t AVPMENUGFX_ALIEN_EPISODE9;   // the picture of the alien's level 9, a bonus level (graphics/Menus/bonus.RIM)
texID_t AVPMENUGFX_ALIEN_EPISODE10;   // the picture of the alien's level 10, a bonus level (graphics/Menus/bonus.RIM)

texID_t AVPMENUGFX_WINNER_SCREEN;   // a demo's winner screen (splash00.RIM of its species, loaded only in a demo build)

texID_t AVPMENUGFX_SPLASH_SCREEN1;   // a demo's splash screen 1 (splash01.RIM of its species, loaded only in a demo build)
texID_t AVPMENUGFX_SPLASH_SCREEN2;   // a demo's splash screen 2 (splash02.RIM of its species, loaded only in a demo build)
texID_t AVPMENUGFX_SPLASH_SCREEN3;   // a demo's splash screen 3 (splash03.RIM of its species, loaded only in a demo build)
texID_t AVPMENUGFX_SPLASH_SCREEN4;   // a demo's splash screen 4 (splash04.RIM of its species, loaded only in a demo build)
texID_t AVPMENUGFX_SPLASH_SCREEN5;   // a demo's splash screen 5 (splash05.RIM of its species, loaded only in a demo build)

extern SCREENDESCRIPTORBLOCK ScreenDescriptorBlock;   // Defined in vdb.cpp: the size of the screen
extern AVPMENU_ELEMENT AvPMenu_SinglePlayer[];   // Defined in menu_data.cpp: the Single Player page's rows, whose three species pictures are set once loaded

// The width in pixels of each letter of the small font. There are 256 entries, one for every value a byte can have,
// so a letter is always turned into an "unsigned char" (a number from 0 to 255) before it is looked up here. This game
// is built with the /J compiler option, which makes a plain char unsigned too, but the code must not depend on that:
// without it a letter above 127, such as an accented letter or a stray byte in a damaged file, would be a negative
// number, and the lookup would read memory from before the start of the table.
char AAFontWidths[256];

// The widest a letter of the small font can be, in pixels. CalculateWidthsOfAAFont starts every letter at this width
// and only ever takes away from it.
#define MAX_SMALL_LETTER_WIDTH 17

// How wide one letter of the small font is, in pixels. Everything in this file that needs a letter's width asks here,
// so the rules for a safe lookup are in one place: the letter is used as a number from 0 to 255, and the answer is
// never more than the widest a letter can be, so any sum of widths can be reasoned about from that one number.
static int SmallLetterWidth(char letter)
{
	int width = AAFontWidths[(unsigned char)letter];

	if (width > MAX_SMALL_LETTER_WIDTH)
	{
		width = MAX_SMALL_LETTER_WIDTH;
	}

	return width;
}

// The most pixels this file counts for any run of text. The text can come from a file, and nothing limits how long it
// is: without a limit, a long enough text would add up to more than an int can hold and wrap round to a wrong width. A
// million pixels is far wider than any screen, so text that reaches the limit could not fit whatever its true width is,
// and no text that can be shown changes. The line count worked out from this width also stays far below the largest
// number an int can hold.
#define MAX_COUNTED_TEXT_WIDTH 1000000

// Adds one width to a running total of widths, and stops at the limit above. Every width sum in this file goes through
// here. The check comes before the adding: it asks whether there is room left, with a subtraction that cannot go
// wrong, where adding first could already have gone past what an int can hold.
static int AddCappedWidth(int total, int width)
{
	if (width > MAX_COUNTED_TEXT_WIDTH - total)
	{
		return MAX_COUNTED_TEXT_WIDTH;
	}

	return total + width;
}

AVPIndexedFont IntroFont_Light;   // the menus' big font: its picture and each letter's width

// Loads the menus' big font from graphics/Menus/IntroFont.RIM: a strip of letters one above the other, its size checked (one letter wide, at most the letters FontWidth has room for); each letter's width is measured from its pixels, and the letters are copied into a texture. A picture that fails leaves the font with none.
static void LoadMenuFont(void)
{
	/* notes on converting to quad textured menu system:

		This function loads a font image with height 8192. We'll want to reorder this to a nice
		compatible square 512 x 512 texture

		224 characters, each 33 pixels high?
		30 pixels wide

		16 x 16 grid?

		15 x 15 = 225, so better

		height:	495
		width : 450

		will fit nicely into a 512 x 512 d3d texture
	*/

	if (IsDemoVersion())
	{
		IntroFont_Light.charHeight = 21;
		IntroFont_Light.nRows    = 8;
		IntroFont_Light.nColumns = 8;
	}
	else
	{
		IntroFont_Light.charHeight = 33;
		IntroFont_Light.nRows    = 15;
		IntroFont_Light.nColumns = 15;
	}

	IntroFont_Light.charWidth = 30;
	IntroFont_Light.swidth = 5;
	IntroFont_Light.ascii  = 32;

	// Until this has worked, the font has no picture. Without this, a failure below would leave the number from last time,
	// which by now can be another picture altogether.
	IntroFont_Light.textureID = MISSING_TEXTURE;

	RimLoader introFontRIM;
	if (!introFontRIM.Open("graphics/Menus/IntroFont.RIM"))
	{
		Con_PrintError("Can't find Menus/IntroFont.RIM");
		return;
	}

	uint32_t width, height;

	introFontRIM.GetDimensions(width, height);

	// The size of this picture comes from the file, so it is checked before anything relies on it. The picture is one
	// long strip of letters, one letter wide, with each letter under the one before it. The game's own picture is
	// 30 wide and 7392 tall, which is 224 letters, and that is exactly what these two limits allow, so they must not
	// get any tighter:
	//  - width: the code that copies the letters into the texture (R_CreateTallFontTexture) takes exactly one letter's
	//    width from each row, so a narrower picture would make it read past the end of the picture.
	//  - height: FontWidth has a slot for each character code, and the letters start at code 32 (the space), so more
	//    letters than the slots left would be written past the end of FontWidth.
	// A picture that fails is treated as a missing one. With these limits the buffer's size below is under a megabyte,
	// so the sum can't get too big for a number to hold, as it could with any size a file chose.
	const uint32_t numChars = height / IntroFont_Light.charHeight;
	const uint32_t numFontWidthSlots = sizeof(IntroFont_Light.FontWidth) / sizeof(IntroFont_Light.FontWidth[0]);

	if ((width != IntroFont_Light.charWidth) || (numChars > numFontWidthSlots - 32))
	{
		Con_PrintError("Menus/IntroFont.RIM is the wrong size for the menu font");
		return;
	}

	// allocate buffer to decode into
	uint8_t *srcBuffer = new uint8_t[width*height*4];

	// Packed data that runs out only shows now, and the rows it didn't reach hold whatever was in memory
	if (!introFontRIM.Decode(srcBuffer, width*4))
	{
		Con_PrintError(std::string("Menus/IntroFont.RIM isn't used, because ") + RimLoader_ProblemWords(introFontRIM.Problem()));
		delete[] srcBuffer;
		return;
	}

	uint8_t *srcPtr = srcBuffer;

	IntroFont_Light.numchars = numChars;
	IntroFont_Light.FontWidth[32] = 5;

	for (int c = 33; c < (32+IntroFont_Light.numchars); c++)
	{
		int y1 = 1+(c-32) * IntroFont_Light.charHeight;

		IntroFont_Light.FontWidth[c] = IntroFont_Light.charWidth + 1;//31;

		for (int x = IntroFont_Light.charWidth - 1; x > 0; x--)
		{
			bool blank = true;

			for (int y = y1; y < y1 + (IntroFont_Light.charHeight-2); y++)
			{
				uint8_t *s = &srcPtr[(x + y * width) * sizeof(uint32_t)];
				if (s[2])
				{
					blank = false;
					break;
				}
			}

			if (blank) {
				IntroFont_Light.FontWidth[c]--;
			}
			else {
				break;
			}
		}
	}

	if (IsDemoVersion())
	{
		// the demo font graphic has no lowercase letters, so set all lowercase entry widths to same as uppercase
		for (int i = 0; i < 26; i++)
		{
			IntroFont_Light.FontWidth['a'+i] = IntroFont_Light.FontWidth['A'+i];
		}
	}

	AVPTEXTURE image;
	image.buffer = srcBuffer;
	image.width  = width;
	image.height = height;

	// we're going to try create a square texture
	IntroFont_Light.textureID = Tex_CreateTallFontTexture("graphics/Menus/IntroFont.RIM", image, TextureUsage_Normal);

	// the texture has its own copy of the letters now
	delete[] srcBuffer;
}

// How wide a text is in the big font, in pixels (no more than MAX_COUNTED_TEXT_WIDTH).
extern int LengthOfMenuText(const char *textPtr)
{
	int width = 0;
	
	while (textPtr && *textPtr) 
	{
		// The game is built with the /J setting, which makes a char run from 0 to 255, so every character has its slot
		// in FontWidth. Going through unsigned char keeps that true in a build without /J, where an accented letter
		// would be a negative number, and so a place in front of the list.
		width = AddCappedWidth(width, IntroFont_Light.FontWidth[(unsigned char) *textPtr]);

		textPtr++;
	}
	return width;
}

// Draws a text in the big font at pX, pY, placed by format; a lit row in the main menus gets the glow behind it (not in the demo). Gives where the text ends.
extern int RenderMenuText(char *textPtr, int pX, int pY, int alpha, enum AVPMENUFORMAT_ID format) 
{
	int width = LengthOfMenuText(textPtr);

	switch (format)
	{
		default:
		GLOBALASSERT("UNKNOWN TEXT FORMAT"==0);
		case AVPMENUFORMAT_LEFTJUSTIFIED:
		{
			// supplied x is correct
			break;
		}
		case AVPMENUFORMAT_RIGHTJUSTIFIED:
		{
			pX -= width;
			break;
		}
		case AVPMENUFORMAT_CENTREJUSTIFIED:
		{
			pX -= width / 2;
			break;
		}
	}

	if (GetAvPMenuState() == MENUSSTATE_INGAMEMENUS)
	{
		// do nothing here for now
	}
	else
	{
		if (alpha > BRIGHTNESS_OF_DARKENED_ELEMENT)
		{
			int size = width - 18;
			if (size < 18) 
				size = 18;

			if (!IsDemoVersion()) {
				DrawMenuTextGlow(pX+18, pY-8, size-18, alpha);
			}
		}
	}

	// we need initial values for cloud effect
	int positionX = pX;
	int positionY = pY;

	while (*textPtr)
	{
		char c = *textPtr++;

		/*
		 * Demo font graphics have no lowercase
		 * letters, so convert all lowercase letters
		 * to uppercase
		 */ 
		if (IsDemoVersion()) {
			c = toupper(c);
		}

		if (c >= ' ')
		{
			uint32_t charWidth = IntroFont_Light.FontWidth[(unsigned int) c];

			c = c - 32;

			int row = (int)(c / IntroFont_Light.nRows); // get row 
			int column = c % IntroFont_Light.nColumns;  // get column from remainder value

			int tex_y = row    * IntroFont_Light.charHeight;
			int tex_x = column * IntroFont_Light.charWidth;

			int topLeftU = tex_x;
			int topLeftV = tex_y;

			DrawTallFontCharacter(positionX, positionY, IntroFont_Light.textureID, topLeftU, topLeftV, charWidth, IntroFont_Light.charHeight, alpha);

			positionX = AddCappedWidth(positionX, (int)charWidth);
		}
	}

	return positionX;
}

// Draws a text in the big font, as RenderMenuText: topY and bottomY aren't used.
extern int RenderMenuText_Clipped(char *textPtr, int pX, int pY, int alpha, enum AVPMENUFORMAT_ID format, int topY, int bottomY) 
{
	RenderMenuText(textPtr, pX, pY, alpha, format); 

	return pX;
}

// Draws a text in the small font, white, placed by format; gives where it ends.
extern int RenderSmallMenuText(char *textPtr, int x, int y, int alpha, enum AVPMENUFORMAT_ID format) 
{
	int length;
	char *ptr;

	switch (format)
	{
		default:
		GLOBALASSERT("UNKNOWN TEXT FORMAT"==0);
		case AVPMENUFORMAT_LEFTJUSTIFIED:
		{
			// supplied x is correct
			break;
		}
		case AVPMENUFORMAT_RIGHTJUSTIFIED:
		{
			length = 0;
			ptr = textPtr;

			while (*ptr)
			{
				length = AddCappedWidth(length, SmallLetterWidth(*ptr++));
			}

			x -= length;
			break;
		}
		case AVPMENUFORMAT_CENTREJUSTIFIED:
		{
			length = 0;
			ptr = textPtr;

			while (*ptr)
			{
				length = AddCappedWidth(length, SmallLetterWidth(*ptr++));
			}

			x -= length/2;
			break;
		}
	}

	LOCALASSERT(x>0);

	x = RenderSmallFontString(textPtr, x, y, alpha, ONE_FIXED, ONE_FIXED, ONE_FIXED);
	return x;
}

// Draws a text in the small font in the colour given, placed by format; gives where it ends.
extern int RenderSmallMenuText_Coloured(char *textPtr, int x, int y, int alpha, enum AVPMENUFORMAT_ID format, int red, int green, int blue) 
{
	switch(format)
	{
		default:
		GLOBALASSERT("UNKNOWN TEXT FORMAT"==0);
		case AVPMENUFORMAT_LEFTJUSTIFIED:
		{
			// supplied x is correct
			break;
		}
		case AVPMENUFORMAT_RIGHTJUSTIFIED:
		{
			int length = 0;
			char *ptr = textPtr;

			while(*ptr)
			{
				length = AddCappedWidth(length, SmallLetterWidth(*ptr++));
			}

			x -= length;
			break;
		}
		case AVPMENUFORMAT_CENTREJUSTIFIED:
		{
			int length = 0;
			char *ptr = textPtr;

			while(*ptr)
			{
				length = AddCappedWidth(length, SmallLetterWidth(*ptr++));
			}

			x -= length/2;
			break;
		}
	}

	LOCALASSERT(x>0);

	x = RenderSmallFontString(textPtr, x, y, alpha, red, green, blue);

	return x;
}

// Draws a text in the HUD's small font (D3D_RenderHUDString), white, placed by format, for the in-game menus.
extern int Hardware_RenderSmallMenuText(char *textPtr, int x, int y, int alpha, enum AVPMENUFORMAT_ID format) 
{
	switch(format)
	{
		default:
		GLOBALASSERT("UNKNOWN TEXT FORMAT"==0);
		case AVPMENUFORMAT_LEFTJUSTIFIED:
		{
			// supplied x is correct
			break;
		}
		case AVPMENUFORMAT_RIGHTJUSTIFIED:
		{
			int length = 0;
			char *ptr = textPtr;

			while (*ptr)
			{
				length = AddCappedWidth(length, SmallLetterWidth(*ptr++));
			}

			x -= length;
			break;
		}
		case AVPMENUFORMAT_CENTREJUSTIFIED:
		{
			int length = 0;
			char *ptr = textPtr;

			while (*ptr)
			{
				length = AddCappedWidth(length, SmallLetterWidth(*ptr++));
			}

			x -= length/2;
			break;
		}
	}

	LOCALASSERT(x>0);

	{
		unsigned int colour = alpha>>8;
		if (colour>255) colour = 255;
		colour = (colour<<24)+0xffffff;

		D3D_RenderHUDString(textPtr,x,y,colour);
	}
	return x;
}

// Draws a text in the HUD's small font in the colour given, placed by format, for the in-game menus.
extern int Hardware_RenderSmallMenuText_Coloured(char *textPtr, int x, int y, int alpha, enum AVPMENUFORMAT_ID format, int red, int green, int blue)
{
	switch(format)
	{
		default:
		GLOBALASSERT("UNKNOWN TEXT FORMAT"==0);
		case AVPMENUFORMAT_LEFTJUSTIFIED:
		{
			// supplied x is correct
			break;
		}
		case AVPMENUFORMAT_RIGHTJUSTIFIED:
		{
			int length = 0;
			char *ptr = textPtr;

			while (*ptr)
			{
				length = AddCappedWidth(length, SmallLetterWidth(*ptr++));
			}

			x -= length;
			break;
		}
		case AVPMENUFORMAT_CENTREJUSTIFIED:
		{
			int length = 0;
			char *ptr = textPtr;

			while (*ptr)
			{
				length = AddCappedWidth(length, SmallLetterWidth(*ptr++));
			}

			x -= length/2;
			break;
		}
	}

	LOCALASSERT(x>0);

	{
		unsigned int colour = alpha>>8;
		if (colour>255) colour = 255;
		colour = (colour<<24);
		colour += MUL_FIXED(red,255)<<16;
		colour += MUL_FIXED(green,255)<<8;
		colour += MUL_FIXED(blue,255);
		D3D_RenderHUDString(textPtr,x,y,colour);
	}
	return x;
}

// Draws the white frame round the key set-up page's keys, as bright as alpha.
extern void RenderKeyConfigRectangle(int alpha)
{
	uint32_t colour = alpha>>8;

	if (colour > 255)
		colour = 255;

	colour = (colour<<24)+0xffffff;

	int segHeight = 2;
	int segWidth = 2;

	int totalWidth = 620;
	int totalHeight = 250;

	int x = 10;
	int y = 150;

	// top horizonal segment
	DrawQuad(x, y, totalWidth, segHeight, NO_TEXTURE, colour, TRANSLUCENCY_NORMAL);

	// draw left segment
	DrawQuad(x, y + segHeight, segWidth, (totalHeight-segHeight*2), NO_TEXTURE, colour, TRANSLUCENCY_NORMAL);

	// right segment
	DrawQuad(x + totalWidth - segWidth, y + segHeight, segWidth, (totalHeight-segHeight*2), NO_TEXTURE, colour, TRANSLUCENCY_NORMAL);

	// bottom segment
	DrawQuad(x, y + totalHeight-segHeight, totalWidth, segHeight, NO_TEXTURE, colour, TRANSLUCENCY_NORMAL);
}

// Draws a filled rectangle in the colour given.
extern void RenderHighlightRectangle(int x1, int y1, int x2, int y2, int r, int g, int b)
{
	D3D_Rectangle(x1, y1, x2, y2, r, g, b, 255);
}

// Draws one letter of the small font at x, y in the colour given; gives its width.
extern int RenderSmallChar(char c, int x, int y, int alpha, int red, int green, int blue)
{
	int alphaR = MUL_FIXED(alpha, red);
	int alphaG = MUL_FIXED(alpha, green);
	int alphaB = MUL_FIXED(alpha, blue);

	int topLeftU = 1+((c-32)&15)*16;
	int topLeftV = 1+((c-32)>>4)*16;

	DrawSmallMenuCharacter(x, y, topLeftU, topLeftV, alphaR, alphaG, alphaB, alphaR);

	return SmallLetterWidth(c);
}

// Draws a text in the small font from sx, sy, letter by letter, in the colour given (nothing for a letter below a space); gives where it ends.
/*static*/extern int RenderSmallFontString(char *textPtr, int sx, int sy, int alpha, int red, int green, int blue)
{
	int alphaR = MUL_FIXED(alpha, red);
	int alphaG = MUL_FIXED(alpha, green);
	int alphaB = MUL_FIXED(alpha, blue);

	while (*textPtr)
	{
		char c = *textPtr++;

		if (c >= ' ')
		{
			int topLeftU = 1+((c-32)&15)*16;
			int topLeftV = 1+((c-32)>>4)*16;

			DrawSmallMenuCharacter(sx, sy, topLeftU, topLeftV, alphaR, alphaG, alphaB, alphaR);

			sx = AddCappedWidth(sx, SmallLetterWidth(c));
		}
	}

	return sx;
}

// The first of RenderSmallFontString_Wrapped's two passes: where the text would end, word by word, in the area, with nothing drawn.
// *end_x is where its last line ends, and *end_y is the top of its last line. Modified 2026-11-10 by Melanikus for the AvP port: moved
// out of RenderSmallFontString_Wrapped as it was, so the Online access page can count its lines by the very same rule, before it lays
// out the page (SmallFontString_WrappedLines, below). The area must be at least 1 pixel wide: a word wider than a whole line is
// divided by the line's width.
static void WrappedTextEnd(const char *textPtr, const RECT *area, int *end_x, int *end_y)
{
	int wordWidth;
	int sx = area->left;
	int sy = area->top;

/*
Determine area used by text , so we can draw it centrally
*/
	const char *textPtr2 = textPtr;
	while (*textPtr2)
	{
		int widthFromSpaces;

		wordWidth = 0;
		
		while (*textPtr2 && *textPtr2==' ') 
		{
			wordWidth = AddCappedWidth(wordWidth, SmallLetterWidth(*textPtr2++));
		}
		
		// Remember how much of the width so far is spaces: if this word moves to a new line, they are not needed.
		widthFromSpaces = wordWidth;
		
		while (*textPtr2 && *textPtr2!=' ') 
		{
			wordWidth = AddCappedWidth(wordWidth, SmallLetterWidth(*textPtr2++));
		}
		
		if (wordWidth > area->right - sx) 
		{
			if (wordWidth > area->right - area->left) 
			{
				int extraLinesNeeded = 0;
				
				wordWidth -= (area->right - sx);
				
				sy += HUD_FONT_HEIGHT;
				sx = area->left;
				
				extraLinesNeeded = wordWidth / (area->right - area->left);
				
				sy += HUD_FONT_HEIGHT * extraLinesNeeded;
				wordWidth %= (area->right - area->left);
				
				if (sy + HUD_FONT_HEIGHT > area->bottom) 
					break;
			}
			else 
			{
				sy += HUD_FONT_HEIGHT;
				sx = area->left;
				
				if (sy + HUD_FONT_HEIGHT > area->bottom) 
					break;
				
				if (wordWidth > area->right - sx) 
					break;
				
				wordWidth -= widthFromSpaces;
			}
		}
		sx = AddCappedWidth(sx, wordWidth);
	}

	*end_x = sx;
	*end_y = sy;
}

// How many lines of the small font the text takes when it's wrapped into a box this wide: the same rule as
// RenderSmallFontString_Wrapped, from the same first pass. 0 for no text, or a box with no width. Added 2026-11-10 by Melanikus for
// the AvP port: the Online access page lays its rows out right under its words, so it counts their lines first.
extern int SmallFontString_WrappedLines(const char *textPtr, int width)
{
	if (!textPtr || !*textPtr || width <= 0)
	{
		return 0;
	}

	// A box far taller than any text could need, so its bottom never cuts the count short. HUD_FONT_HEIGHT is added to a line's top
	// before it's compared with this, and a text of a million pixels' width (MAX_COUNTED_TEXT_WIDTH) is at most a million lines of 15,
	// both far below what an int holds.
	RECT const area = { 0, 0, width, 0x3FFFFFFF };
	int endX = 0;
	int endY = 0;
	WrappedTextEnd(textPtr, &area, &endX, &endY);
	return endY / HUD_FONT_HEIGHT + 1;
}

// Draws a text in the small font wrapped into area: centred across when it takes one line, and down the area when it fits; gives where it ended (output_x, output_y), when asked.
extern void RenderSmallFontString_Wrapped(char *textPtr, RECT* area, int alpha, int* output_x, int* output_y)
{
	// text on menus in bottom black space
	int wordWidth;
	int sx = area->left;
	int sy = area->top;

	WrappedTextEnd(textPtr, area, &sx, &sy);

	if (sy == area->top)
	{
		sx = area->left + (area->right-sx)/2;
	} 
	else 
	{
		sx = area->left;
	}
	
	sy += HUD_FONT_HEIGHT;
	if (sy < area->bottom) 
	{
		sy = area->top + (area->bottom - sy) / 2;
	} 
	else 
	{
		sy = area->top;
	}

	while (*textPtr) 
	{
		const char* textPtr2 = textPtr;
		wordWidth = 0;
		
		while (*textPtr2 && *textPtr2==' ') {
			wordWidth = AddCappedWidth(wordWidth, SmallLetterWidth(*textPtr2++));
		}
		
		while (*textPtr2 && *textPtr2!=' ') {
			wordWidth = AddCappedWidth(wordWidth, SmallLetterWidth(*textPtr2++));
		}
		
		if (wordWidth > area->right-sx) 
		{
			if (wordWidth>area->right - area->left) 
			{
				/* 
				  word is too long too fit on one line 
				  so we'll just have to allow it to be split
				 */
			} 
			else 
			{
				sy += HUD_FONT_HEIGHT;
				sx = area->left;
				
				if (sy + HUD_FONT_HEIGHT > area->bottom) break;
				
				if (wordWidth > area->right - sx) 
					break;
				
				while (*textPtr && *textPtr==' ') {
					textPtr++;
				}
			}
		}

		while (*textPtr && *textPtr==' ') 
		{
			sx = AddCappedWidth(sx, SmallLetterWidth(*textPtr++));
		}
		
		if (sx > area->right) 
		{
			while (sx > area->right) 
			{
				sx -= (area->right - area->left);
				sy += HUD_FONT_HEIGHT;
			}
			
			if (sy + HUD_FONT_HEIGHT> area->bottom) 
				break;
		}
		
		while (*textPtr && *textPtr != ' ') 
		{
			char c = *textPtr++;
			int letterWidth = SmallLetterWidth(c);
			
			if (AddCappedWidth(sx, letterWidth) > area->right) 
			{
				sx = area->left;
				sy += HUD_FONT_HEIGHT;
				
				if (sy + HUD_FONT_HEIGHT > area->bottom) 
					break;
			}
			
			if (c>=' ' || c<='z') 
			{
				int topLeftU = 1+((c-32)&15)*16;
				int topLeftV = 1+((c-32)>>4)*16;

				DrawSmallMenuCharacter(sx, sy, topLeftU, topLeftV, ONE_FIXED, ONE_FIXED, ONE_FIXED, alpha);

				sx = AddCappedWidth(sx, SmallLetterWidth(c));
			}
		}
	}
	
	if (output_x) *output_x=sx;
	if (output_y) *output_y=sy;
}

// Loads the menus' pictures from graphics/Menus (and a demo's splash screens).
void LoadAllMenuTextures()
{
	AVPMENUGFX_CLOUDY = Tex_CreateFromRIM("graphics/Menus/fractal.RIM");
#if 0
	if (IsDemoVersion()) {
		AVPMENUGFX_SMALL_FONT = Tex_CreateFromRIM("graphics/Menus/smallfont.RIM");
	}
	else {
		AVPMENUGFX_SMALL_FONT = Tex_CreateFromRIM("graphics/Common/aa_font.RIM");
	}
#endif
	AVPMENUGFX_COPYRIGHT_SCREEN = Tex_CreateFromRIM("graphics/Menus/Copyright.RIM");

	AVPMENUGFX_PRESENTS        = Tex_CreateFromRIM("graphics/Menus/FIandRD.RIM");
	AVPMENUGFX_AREBELLIONGAME  = Tex_CreateFromRIM("graphics/Menus/presents.RIM");
	AVPMENUGFX_ALIENSVPREDATOR = Tex_CreateFromRIM("graphics/Menus/AliensVPredator.RIM");

//	AVPMENUGFX_SLIDERBAR       = Tex_CreateFromRIM("graphics/Menus/SliderBar.RIM");
//	AVPMENUGFX_SLIDER          = Tex_CreateFromRIM("graphics/Menus/Slider.RIM");

	AVPMENUGFX_BACKDROP        = Tex_CreateFromRIM("graphics/Menus/Starfield.RIM");
	AVPMENUGFX_ALIENS_LOGO     = Tex_CreateFromRIM("graphics/Menus/aliens.RIM");
	AVPMENUGFX_ALIEN_LOGO      = Tex_CreateFromRIM("graphics/Menus/Alien.RIM");
	AVPMENUGFX_MARINE_LOGO     = Tex_CreateFromRIM("graphics/Menus/Marine.RIM");
	AVPMENUGFX_PREDATOR_LOGO   = Tex_CreateFromRIM("graphics/Menus/Predator.RIM");

	AVPMENUGFX_GLOWY_LEFT      = Tex_CreateFromRIM("graphics/Menus/glowy_left.RIM");
	AVPMENUGFX_GLOWY_MIDDLE    = Tex_CreateFromRIM("graphics/Menus/glowy_middle.RIM");
	AVPMENUGFX_GLOWY_RIGHT     = Tex_CreateFromRIM("graphics/Menus/glowy_right.RIM");

	AVPMENUGFX_MARINE_EPISODE1 = Tex_CreateFromRIM("graphics/Menus/MarineEpisode1.RIM");
	AVPMENUGFX_MARINE_EPISODE2 = Tex_CreateFromRIM("graphics/Menus/MarineEpisode2.RIM");
	AVPMENUGFX_MARINE_EPISODE3 = Tex_CreateFromRIM("graphics/Menus/MarineEpisode3.RIM");
	AVPMENUGFX_MARINE_EPISODE4 = Tex_CreateFromRIM("graphics/Menus/MarineEpisode4.RIM");
	AVPMENUGFX_MARINE_EPISODE5 = Tex_CreateFromRIM("graphics/Menus/MarineEpisode5.RIM");
	AVPMENUGFX_MARINE_EPISODE6 = Tex_CreateFromRIM("graphics/Menus/MarineEpisode6.RIM");

	AVPMENUGFX_MARINE_EPISODE7  = Tex_CreateFromRIM("graphics/Menus/bonus.RIM");
	AVPMENUGFX_MARINE_EPISODE8  = Tex_CreateFromRIM("graphics/Menus/bonus.RIM");
	AVPMENUGFX_MARINE_EPISODE9  = Tex_CreateFromRIM("graphics/Menus/bonus.RIM");
	AVPMENUGFX_MARINE_EPISODE10 = Tex_CreateFromRIM("graphics/Menus/bonus.RIM");
	AVPMENUGFX_MARINE_EPISODE11 = Tex_CreateFromRIM("graphics/Menus/bonus.RIM");

	AVPMENUGFX_PREDATOR_EPISODE1 = Tex_CreateFromRIM("graphics/Menus/PredatorEpisode1.RIM");
	AVPMENUGFX_PREDATOR_EPISODE2 = Tex_CreateFromRIM("graphics/Menus/PredatorEpisode2.RIM");
	AVPMENUGFX_PREDATOR_EPISODE3 = Tex_CreateFromRIM("graphics/Menus/PredatorEpisode3.RIM");
	AVPMENUGFX_PREDATOR_EPISODE4 = Tex_CreateFromRIM("graphics/Menus/PredatorEpisode4.RIM");
	AVPMENUGFX_PREDATOR_EPISODE5 = Tex_CreateFromRIM("graphics/Menus/PredatorEpisode5.RIM");
	AVPMENUGFX_PREDATOR_EPISODE6 = Tex_CreateFromRIM("graphics/Menus/PredatorEpisode5.RIM");

	AVPMENUGFX_PREDATOR_EPISODE7  = Tex_CreateFromRIM("graphics/Menus/bonus.RIM");
	AVPMENUGFX_PREDATOR_EPISODE8  = Tex_CreateFromRIM("graphics/Menus/bonus.RIM");
	AVPMENUGFX_PREDATOR_EPISODE9  = Tex_CreateFromRIM("graphics/Menus/bonus.RIM");
	AVPMENUGFX_PREDATOR_EPISODE10 = Tex_CreateFromRIM("graphics/Menus/bonus.RIM");
	AVPMENUGFX_PREDATOR_EPISODE11 = Tex_CreateFromRIM("graphics/Menus/bonus.RIM");

	AVPMENUGFX_ALIEN_EPISODE1  = Tex_CreateFromRIM("graphics/Menus/AlienEpisode2.RIM");
	AVPMENUGFX_ALIEN_EPISODE2  = Tex_CreateFromRIM("graphics/Menus/AlienEpisode4.RIM");
	AVPMENUGFX_ALIEN_EPISODE3  = Tex_CreateFromRIM("graphics/Menus/AlienEpisode1.RIM");
	AVPMENUGFX_ALIEN_EPISODE4  = Tex_CreateFromRIM("graphics/Menus/AlienEpisode3.RIM");
	AVPMENUGFX_ALIEN_EPISODE5  = Tex_CreateFromRIM("graphics/Menus/AlienEpisode5.RIM");
	AVPMENUGFX_ALIEN_EPISODE6  = Tex_CreateFromRIM("graphics/Menus/bonus.RIM");
	AVPMENUGFX_ALIEN_EPISODE7  = Tex_CreateFromRIM("graphics/Menus/bonus.RIM");
	AVPMENUGFX_ALIEN_EPISODE8  = Tex_CreateFromRIM("graphics/Menus/bonus.RIM");
	AVPMENUGFX_ALIEN_EPISODE9  = Tex_CreateFromRIM("graphics/Menus/bonus.RIM");
	AVPMENUGFX_ALIEN_EPISODE10 = Tex_CreateFromRIM("graphics/Menus/bonus.RIM");

	// Demo Splash screens
	#if MARINE_DEMO
		AVPMENUGFX_WINNER_SCREEN = Tex_CreateFromRIM("graphics/MarineSplash/splash00.RIM");

		AVPMENUGFX_SPLASH_SCREEN1 = Tex_CreateFromRIM("graphics/MarineSplash/splash01.RIM");
		AVPMENUGFX_SPLASH_SCREEN2 = Tex_CreateFromRIM("graphics/MarineSplash/splash02.RIM");
		AVPMENUGFX_SPLASH_SCREEN3 = Tex_CreateFromRIM("graphics/MarineSplash/splash03.RIM");
		AVPMENUGFX_SPLASH_SCREEN4 = Tex_CreateFromRIM("graphics/MarineSplash/splash04.RIM");
		AVPMENUGFX_SPLASH_SCREEN5 = Tex_CreateFromRIM("graphics/MarineSplash/splash05.RIM");
	#elif ALIEN_DEMO
		AVPMENUGFX_WINNER_SCREEN = Tex_CreateFromRIM("graphics/AlienSplash/splash00.RIM");

		AVPMENUGFX_SPLASH_SCREEN1 = Tex_CreateFromRIM("graphics/AlienSplash/splash01.RIM");
		AVPMENUGFX_SPLASH_SCREEN2 = Tex_CreateFromRIM("graphics/AlienSplash/splash02.RIM");
		AVPMENUGFX_SPLASH_SCREEN3 = Tex_CreateFromRIM("graphics/AlienSplash/splash03.RIM");
		AVPMENUGFX_SPLASH_SCREEN4 = Tex_CreateFromRIM("graphics/AlienSplash/splash04.RIM");
		AVPMENUGFX_SPLASH_SCREEN5 = Tex_CreateFromRIM("graphics/AlienSplash/splash05.RIM");
	#elif PREDATOR_DEMO
		AVPMENUGFX_WINNER_SCREEN = Tex_CreateFromRIM("graphics/PredatorSplash/splash00.RIM");

		AVPMENUGFX_SPLASH_SCREEN1 = Tex_CreateFromRIM("graphics/PredatorSplash/splash01.RIM");
		AVPMENUGFX_SPLASH_SCREEN2 = Tex_CreateFromRIM("graphics/PredatorSplash/splash02.RIM");
		AVPMENUGFX_SPLASH_SCREEN3 = Tex_CreateFromRIM("graphics/PredatorSplash/splash03.RIM");
		AVPMENUGFX_SPLASH_SCREEN4 = Tex_CreateFromRIM("graphics/PredatorSplash/splash04.RIM");
		AVPMENUGFX_SPLASH_SCREEN5 = Tex_CreateFromRIM("graphics/PredatorSplash/splash05.RIM");
	#endif
}

// Loads the menus' pictures and big font, a fresh picture budget first, and gives the Single Player page its three species pictures.
extern void LoadAllAvPMenuGfx(void)
{
	// Coming back from a level, what it spent on pictures still counts, and a level that spent it all would leave the menus
	// with none. The menus are the game's own, so they start again.
	RimLoader_NewLevel();

	LoadAllMenuTextures();
	LoadMenuFont();
//	CalculateWidthsOfAAFont();

	// call a function to remove the red grid from the small font texture- only if the texture is loaded
/*
	if (MISSING_TEXTURE != AVPMENUGFX_SMALL_FONT)
	{
		DeRedTexture((Texture)Tex_GetTextureDetails(AVPMENUGFX_SMALL_FONT));
	}
*/
	/*
		AVPMENUGFX_ALIEN_LOGO and friends were originally constants that could be assigned at 
		compile time (done in AvP_MenuData.c). As the IDs are no longer constants, we set them to 0
		at compile time, then update them here once they've been loaded and assigned a valid textureID
	*/
	AvPMenu_SinglePlayer[0].textureID = AVPMENUGFX_ALIEN_LOGO;
	AvPMenu_SinglePlayer[1].textureID = AVPMENUGFX_MARINE_LOGO;
	AvPMenu_SinglePlayer[2].textureID = AVPMENUGFX_PREDATOR_LOGO;
}

// Lets go of the menus' pictures and big font; the cloudy picture, the sliders and the small font stay until the game ends.
extern void ReleaseAllAvPMenuGfx(void)
{
	// common menu textures such as small font, menu sliders and the scrolling cloud effect are kept in memory
	// between main and ingame menus. they are released when the render device is shutdown on game exit

	Tex_Release(AVPMENUGFX_COPYRIGHT_SCREEN);
	Tex_Release(AVPMENUGFX_PRESENTS);
	Tex_Release(AVPMENUGFX_AREBELLIONGAME);
	Tex_Release(AVPMENUGFX_ALIENSVPREDATOR);
	Tex_Release(AVPMENUGFX_BACKDROP);
	Tex_Release(AVPMENUGFX_ALIENS_LOGO);
	Tex_Release(AVPMENUGFX_ALIEN_LOGO);
	Tex_Release(AVPMENUGFX_MARINE_LOGO);
	Tex_Release(AVPMENUGFX_PREDATOR_LOGO);
	Tex_Release(AVPMENUGFX_GLOWY_LEFT);
	Tex_Release(AVPMENUGFX_GLOWY_MIDDLE);
	Tex_Release(AVPMENUGFX_GLOWY_RIGHT);
	Tex_Release(AVPMENUGFX_MARINE_EPISODE1);
	Tex_Release(AVPMENUGFX_MARINE_EPISODE2);
	Tex_Release(AVPMENUGFX_MARINE_EPISODE3);
	Tex_Release(AVPMENUGFX_MARINE_EPISODE4);
	Tex_Release(AVPMENUGFX_MARINE_EPISODE5);
	Tex_Release(AVPMENUGFX_MARINE_EPISODE6);
	Tex_Release(AVPMENUGFX_MARINE_EPISODE7);
	Tex_Release(AVPMENUGFX_MARINE_EPISODE8);
	Tex_Release(AVPMENUGFX_MARINE_EPISODE9);
	Tex_Release(AVPMENUGFX_MARINE_EPISODE10);
	Tex_Release(AVPMENUGFX_MARINE_EPISODE11);
	Tex_Release(AVPMENUGFX_PREDATOR_EPISODE1);
	Tex_Release(AVPMENUGFX_PREDATOR_EPISODE2);
	Tex_Release(AVPMENUGFX_PREDATOR_EPISODE3);
	Tex_Release(AVPMENUGFX_PREDATOR_EPISODE4);
	Tex_Release(AVPMENUGFX_PREDATOR_EPISODE5);
	Tex_Release(AVPMENUGFX_PREDATOR_EPISODE6);
	Tex_Release(AVPMENUGFX_PREDATOR_EPISODE7);
	Tex_Release(AVPMENUGFX_PREDATOR_EPISODE8);
	Tex_Release(AVPMENUGFX_PREDATOR_EPISODE9);
	Tex_Release(AVPMENUGFX_PREDATOR_EPISODE10);
	Tex_Release(AVPMENUGFX_PREDATOR_EPISODE11);
	Tex_Release(AVPMENUGFX_ALIEN_EPISODE1);
	Tex_Release(AVPMENUGFX_ALIEN_EPISODE2);
	Tex_Release(AVPMENUGFX_ALIEN_EPISODE3);
	Tex_Release(AVPMENUGFX_ALIEN_EPISODE4);
	Tex_Release(AVPMENUGFX_ALIEN_EPISODE5);
	Tex_Release(AVPMENUGFX_ALIEN_EPISODE6);
	Tex_Release(AVPMENUGFX_ALIEN_EPISODE7);
	Tex_Release(AVPMENUGFX_ALIEN_EPISODE8);
	Tex_Release(AVPMENUGFX_ALIEN_EPISODE9);
	Tex_Release(AVPMENUGFX_ALIEN_EPISODE10);
	Tex_Release(AVPMENUGFX_WINNER_SCREEN);
	Tex_Release(AVPMENUGFX_SPLASH_SCREEN1);
	Tex_Release(AVPMENUGFX_SPLASH_SCREEN2);
	Tex_Release(AVPMENUGFX_SPLASH_SCREEN3);
	Tex_Release(AVPMENUGFX_SPLASH_SCREEN4);
	Tex_Release(AVPMENUGFX_SPLASH_SCREEN5);

	Tex_Release(IntroFont_Light.textureID);
	IntroFont_Light.textureID = MISSING_TEXTURE;
}

// Draws a menu picture with its top at topleftY, placed across by format, as bright as alpha; nothing when it starts off the right of the screen.
extern void DrawAvPMenuGfx(texID_t textureID, int topleftX, int topleftY, int alpha, enum AVPMENUFORMAT_ID format)
{
	uint32_t texWidth, texHeight;
	Tex_GetDimensions(textureID, texWidth, texHeight);

	switch (format)
	{
		default:
		GLOBALASSERT("UNKNOWN TEXT FORMAT"==0);
		case AVPMENUFORMAT_LEFTJUSTIFIED:
		{
			// supplied x is correct
			break;
		}
		case AVPMENUFORMAT_RIGHTJUSTIFIED:
		{
			topleftX -= texWidth;
			break;
		}
		case AVPMENUFORMAT_CENTREJUSTIFIED:
		{
			topleftX -= texWidth / 2;
			break;
		}
	}

	int32_t width = texWidth;

	if (640 - topleftX < width) {
		width = 640 - topleftX;
	}

	if (width <= 0) {
		return;
	}

	if (alpha > ONE_FIXED) { // ONE_FIXED = 65536
		alpha = ONE_FIXED;
	}

	DrawAlphaMenuQuad(topleftX, topleftY, textureID, alpha);
}

// The same as DrawAvPMenuGfx: nothing is faded.
extern void DrawAvPMenuGfx_Faded(texID_t textureID, int topleftX, int topleftY, int alpha,enum AVPMENUFORMAT_ID format)
{
	uint32_t texWidth, texHeight;
	Tex_GetDimensions(textureID, texWidth, texHeight);

	switch(format)
	{
		default:
		GLOBALASSERT("UNKNOWN TEXT FORMAT"==0);
		case AVPMENUFORMAT_LEFTJUSTIFIED:
		{
			// supplied x is correct
			break;
		}
		case AVPMENUFORMAT_RIGHTJUSTIFIED:
		{
			topleftX -= texWidth;
			break;
		}
		case AVPMENUFORMAT_CENTREJUSTIFIED:
		{
			topleftX -= texWidth / 2;
			break;
		}
	}
	
	int32_t length = texWidth;//gfxPtr->Width;

	if (/*ScreenDescriptorBlock.SDB_Width*/640 - topleftX < length) {
		length = /*ScreenDescriptorBlock.SDB_Width*/640 - topleftX;
	}

	if (length <= 0) {
		return;
	}

	if (alpha > ONE_FIXED) { // ONE_FIXED = 65536
		alpha = ONE_FIXED;
	}

	DrawAlphaMenuQuad(topleftX, topleftY, textureID, alpha);
}

// The same as DrawAvPMenuGfx: topY and bottomY aren't used.
extern void DrawAvPMenuGfx_Clipped(texID_t textureID, int topleftX, int topleftY, int alpha,enum AVPMENUFORMAT_ID format, int topY, int bottomY)
{
	uint32_t texWidth, texHeight;
	Tex_GetDimensions(textureID, texWidth, texHeight);

	switch (format)
	{
		default:
		GLOBALASSERT("UNKNOWN TEXT FORMAT"==0);
		case AVPMENUFORMAT_LEFTJUSTIFIED:
		{
			// supplied x is correct
			break;
		}
		case AVPMENUFORMAT_RIGHTJUSTIFIED:
		{
			topleftX -= texWidth;
			break;
		}
		case AVPMENUFORMAT_CENTREJUSTIFIED:
		{
			topleftX -= texWidth / 2;
			break;
		}
	}

	int32_t length = texWidth;

	if (/*ScreenDescriptorBlock.SDB_Width*/640 - topleftX < length) {
		length = /*ScreenDescriptorBlock.SDB_Width*/640 - topleftX;
	}

	if (length <= 0) {	
		return;
	}

	if (alpha > ONE_FIXED) { // ONE_FIXED = 65536
		alpha = ONE_FIXED;
	}

	DrawAlphaMenuQuad(topleftX, topleftY, textureID, alpha);
}

// How tall a menu picture is.
extern int HeightOfMenuGfx(texID_t textureID)
{
	uint32_t texWidth, texHeight;
	Tex_GetDimensions(textureID, texWidth, texHeight);

	return texHeight;
}

extern texID_t AAFontImageNumber;   // Defined in d3d_hud.cpp: the small font's picture, which the widths below are measured from

// For a font that can't be measured. Letters that all take up room can be read, more or less, and letters with no width would all land on one spot.
static void GiveEveryLetterOneWidth()
{
	for (int c = 33; c < 256; c++)
	{
		AAFontWidths[c] = MAX_SMALL_LETTER_WIDTH;
	}

	AAFontWidths[32] = 3;
}

// Works out how wide each letter is, by looking for the last column with anything in it at the place the letter should be. font_checks.h has where that is.
/*static*/ void CalculateWidthsOfAAFont()
{
	if (MISSING_TEXTURE == AAFontImageNumber)
	{
		// the texture isn't loaded or hasn't loaded correctly so we can't perform the width calculation
		GiveEveryLetterOneWidth();
		return;
	}

	// what the card really made, which is what's in memory, whatever was asked for
	Texture const &fontDetails = Tex_GetTextureDetails(AAFontImageNumber);
	uint32_t const textureWidth  = fontDetails.realWidth;
	uint32_t const textureHeight = fontDetails.realHeight;

	int nChars;

	if (IsDemoVersion()) {
		nChars = 64;
	}
	else {
		nChars = 255;
	}

	// The picture is a file anyone can replace, and the places below are fixed, so it might not reach them.
	if (!FontChecks_LettersFit(textureWidth, textureHeight, nChars, HUD_FONT_WIDTH, HUD_FONT_HEIGHT))
	{
		Con_PrintError("The font picture is too small to hold its letters, so they all get one width");
		GiveEveryLetterOneWidth();
		return;
	}

	uint8_t *originalSrcPtr = NULL;
	uint32_t pitch = 0;

	if (!Tex_Lock(AAFontImageNumber, &originalSrcPtr, &pitch))
	{
		Con_PrintError("CalculateWidthsOfAAFont() failed - Can't lock texture");
		return;
	}

	// the check above took each row to be at least as long as the picture is wide
	if (pitch < textureWidth * 4)
	{
		Con_PrintError("The font picture's rows are shorter than its width, so its letters all get one width");
		Tex_Unlock(AAFontImageNumber);
		GiveEveryLetterOneWidth();
		return;
	}

	AAFontWidths[32] = 3;

	for (int c = 33; c < nChars; c++)
	{
		AAFontWidths[c] = (char)FontChecks_LetterWidth(originalSrcPtr, pitch, c, HUD_FONT_WIDTH, HUD_FONT_HEIGHT, MAX_SMALL_LETTER_WIDTH);
	}

	Tex_Unlock(AAFontImageNumber);
}
