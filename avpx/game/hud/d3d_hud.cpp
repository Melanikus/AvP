// AvP port by Barry Duncan.
// Modified 2026-11-03 for the AvP port:
//   an angle from a save file is kept between 0 and 4095 before a sine or cosine lookup
// Modified 2026-11-11 for the AvP port:
//   the effects sheet is loaded as a sheet of small pictures (kEffectsSheetCell), so the light flare's glow has no white line along its
//   bottom
// Modified 2026-11-08 for the AvP port:
//   the HUD's size comes from the screen's height and the player's HUD size, for every species, and a change shows from the next frame
//   (see hud_scale.h); the alien's health bar is as wide as a 4:3 screen; the gunsight is drawn at the HUD's size;
//   DrawPredatorEnergyBar is gone, because nothing ever called it; the log says each new size the HUD is drawn at. Reported by Bobblen;
//   follows Bobblen's avp-forever (commit a53f482), rewritten
#include "3dc.h"
#include "module.h"
#include "strategy_def.h"
#include "gamedef.h"
#include "bh_types.h"
#include "hud_gfx.h"
#include "huddefs.h"
#include "kshape.h"
#include "chunk_textures.h"
#include "hud_layout.h"
#include "language.h"
#include "tables.h"
#include "renderer.h"
#include "r2base.h"
#include "chunk_load.hpp" // c++ header which ignores class definitions/member functions if __cplusplus is not defined ?
#include "d3d_hud.h"
#define UseLocalAssert FALSE
#include "ourasert.h"
#include "vision.h"
#include "kshape.h"
#include "hud_scale.h"
#include "view_settings.h"
#include "logstring.h"
#include "avpx_data.h"   // AvPx's stock water pictures, made here beside the stock water's own (2026-11-29)
#include "planet_picture.h"   // AvPxPictures_Where: the sky clouds' picture, the game's folder's copy or the editor's own

// D3D_RenderHUDString_Centred: Defined in d3d_render.cpp: draws the text stringPtr in the HUD's font, centred on centreX, at the row y, in the colour given.
extern void D3D_RenderHUDString_Centred(char *stringPtr, uint32_t centreX, uint32_t y, uint32_t colour);
// D3D_RenderHUDNumber_Centred: Defined in d3d_render.cpp: draws the number in the HUD's font, centred on x, at the row y, in the colour given.
extern void D3D_RenderHUDNumber_Centred(uint32_t number, uint32_t x, uint32_t y, uint32_t colour);

#define RGBLIGHT_MAKE(rr,gg,bb) \
( \
	LCCM_NORMAL == d3d_light_ctrl.ctrl ? \
		RGB_MAKE(rr, gg, bb) \
	: LCCM_CONSTCOLOUR == d3d_light_ctrl.ctrl ? \
		RGB_MAKE(MUL_FIXED(rr, d3d_light_ctrl.r), MUL_FIXED(gg, d3d_light_ctrl.g), MUL_FIXED(bb, d3d_light_ctrl.b)) \
	: \
		RGB_MAKE(d3d_light_ctrl.GetR(rr), d3d_light_ctrl.GetG(gg), d3d_light_ctrl.GetB(bb)) \
)
#define RGBALIGHT_MAKE(rr,gg,bb,aa) \
( \
		RGBA_MAKE(rr,gg,bb,aa) \
)

// D3D_DrawHUDFontCharacter: Draws one character of the HUD's font, as the description charDescPtr says: which character, where, and its colour and transparency (defined further down).
void D3D_DrawHUDFontCharacter(HUDCharDesc *charDescPtr);
// D3D_DrawHUDDigit: Draws one numeral of the marine's or alien's HUD, as the description charDescPtr says (defined further down).
void D3D_DrawHUDDigit(HUDCharDesc *charDescPtr);

// YClipMotionTrackerVertices: Cuts the line between two corners of the motion tracker's picture off where it crosses the top of the screen (row 0), moving the corner that is outside and what it reads of the picture with it.
extern void YClipMotionTrackerVertices(struct VertexTag *v1, struct VertexTag *v2);
/* HUD globals */
extern SCREENDESCRIPTORBLOCK ScreenDescriptorBlock;
// Defined in game.cpp: the name of the level that is loaded.
extern char LevelName[];
// How see-through the HUD is drawn, 0 (not drawn) to 255 (solid); the console variable of that name sets it.
signed int HUDTranslucencyLevel = 64;

// The effects sheet (graphics/Common/partclfx.RIM) is many small pictures side by side: the particles' and the light flare's glow, in
// squares of 64 texels, and some of those cut into squares of 32. Loaded with 32, a see-through texel takes colour only from its own
// square, never from the next picture across the line (rim_edges.h). Before, the glow's bottom row took the white of the picture below
// it, and every light's glow had a thin white line under it. Added 2026-11-11 for the AvP port.
static uint32_t const kEffectsSheetCell = 32;
// Half the width of the motion tracker's picture on the screen, in pixels.
static int MotionTrackerHalfWidth;
// The size of the motion tracker's picture in its texture, in pixels.
static int MotionTrackerTextureSize;
// The row of the screen that is the centre of the motion tracker.
static int MotionTrackerCentreY;
// The column of the screen that is the centre of the motion tracker.
static int MotionTrackerCentreX;
// The height of a motion tracker blip, in pixels.
static int MT_BlipHeight;
// The width of a motion tracker blip, in pixels.
static int MT_BlipWidth;
// The blue bar along the bottom of the marine's HUD that the motion tracker and the numbers sit on: where it is, and its picture.
static HUDImageDesc BlueBar;

// The texture of the marine's HUD picture.
texID_t HUDImageNumber;
// The texture of the effects picture (particles, glows and the alien's health bar).
texID_t SpecialFXImageNumber;
// The texture of the smoke picture.
texID_t SmokyImageNumber;
// The texture of the water picture the level uses for its shiny surfaces.
texID_t ChromeImageNumber;
// The texture of the cloud picture the game has always had.
texID_t CloudyImageNumber;
// The texture of the sky's clouds picture of AvPx, or MISSING_TEXTURE when its file is not there.
texID_t SkyCloudsImageNumber = MISSING_TEXTURE;
static bool skyCloudsAreEditorsOwn = false;   // the picture was read from the editor's own copy (THE SECOND FOLDER, planet_picture.h)

// SkyCloudsPicture: Gives the texture to draw the sky's clouds with: AvPx's own picture, or the game's cloud picture when that is not there.
texID_t SkyCloudsPicture()
{
	return (SkyCloudsImageNumber != MISSING_TEXTURE) ? SkyCloudsImageNumber : CloudyImageNumber;
}

// SkyClouds_From: Says in words which picture the sky's clouds are drawn from, for the editor's state line.
char const *SkyClouds_From()
{
	static std::string const editorsOwn = std::string(kSkyCloudsFile) + kAvPxPicturesEditorsOwn;

	if (SkyCloudsImageNumber != MISSING_TEXTURE)
	{
		return skyCloudsAreEditorsOwn ? editorsOwn.c_str() : kSkyCloudsFile;
	}

	return (CloudyImageNumber != MISSING_TEXTURE) ? "graphics/Common/cloudy.RIM" : "none";
}
// The texture of the burning picture.
texID_t BurningImageNumber;
// The texture of the HUD's fonts.
texID_t HUDFontsImageNumber;
// The texture of the predator's vision change picture.
texID_t PredatorVisionChangeImageNumber;
// The texture of the numbers of the predator's HUD.
texID_t PredatorNumbersImageNumber;
// The texture of the picture of static.
texID_t StaticImageNumber;
// The texture of the alien's tongue picture.
texID_t AlienTongueImageNumber;
// The texture of the menu font's picture.
texID_t AAFontImageNumber;
// The texture of the water shaft's water picture.
texID_t WaterShaftImageNumber;

// How big the HUD is drawn, in fixed point where 65536 is 1; HUD_FollowTheScreen sets it, for every species.
fixed_t HUDScaleFactor;
// How big the motion tracker is drawn, in fixed point; the console variable of that name can change it.
fixed_t MotionTrackerScale;

// The word for the kind of game whose HUD pictures are loaded: "marine", "alien", "predator" or "multip" for a network game.
const char *cl_pszGameMode = NULL;

// Where one font's characters are in its picture: the offset of the first, and the height and width of each.
static struct HUDFontDescTag HUDFontDesc[] =
{
	//MARINE_HUD_FONT_BLUE,
	{
		225,//XOffset
		24,//Height
		16,//Width
	},
	//MARINE_HUD_FONT_RED,
	{
		242,//XOffset
		24,//Height
		14,//Width
	},
	//MARINE_HUD_FONT_MT_SMALL,
	{
		232,//XOffset
		12,//Height
		8,//Width
	},
	//MARINE_HUD_FONT_MT_BIG,
	{
		241,//XOffset
		24,//Height
		14,//Width
	},
};

#define BLUE_BAR_WIDTH ((203-0)+1)
#define BLUE_BAR_HEIGHT ((226-195)+1)

// D3D_BLTDigitToHUD: Draws one digit of a HUD number in the font given, at x and y (a negative x counts from the right of the screen) (defined further down).
void D3D_BLTDigitToHUD(char digit, int x, int y, int font);

// LoadCommonTextures: Loads the pictures every species' HUD needs: the species' own, the fonts, the effects picture, the clouds, the burning picture and the level's water picture (defined further down).
void LoadCommonTextures(void);
// D3D_InitialiseMarineHUD: Loads the marine's HUD picture and places the blue bar, the motion tracker and its blips, and the HUD's size on this screen (defined further down).
void D3D_InitialiseMarineHUD(void);

// PlatformSpecificInitMarineHUD: Sets up the marine's HUD pictures: the marine's own and the common ones.
void PlatformSpecificInitMarineHUD()
{
	D3D_InitialiseMarineHUD();
	LoadCommonTextures();
}

// PlatformSpecificInitAlienHUD: Sets up the alien's HUD pictures; in a network game the marine's as well.
void PlatformSpecificInitAlienHUD()
{
	/* set game mode: different, though for multiplayer game */
	if (AvP.Network == I_No_Network)
	{
		cl_pszGameMode = "alien";
		LoadCommonTextures();
	}
	else
	{
		cl_pszGameMode = "multip";
		/* load in sfx */
		LoadCommonTextures();
		// load marine stuff as well
		D3D_InitialiseMarineHUD();
	}
}

// PlatformSpecificInitPredatorHUD: Sets up the predator's HUD pictures; in a network game the marine's as well.
void PlatformSpecificInitPredatorHUD()
{
	/* set game mode: different, though for multiplayer game */
	if (AvP.Network == I_No_Network)
	{
		cl_pszGameMode = "predator";
		/* load in sfx */
		LoadCommonTextures();
	}
	else
	{
		cl_pszGameMode = "multip";
		/* load in sfx */
		LoadCommonTextures();
		//load marine stuff as well
		D3D_InitialiseMarineHUD();
	}
}

// Draw_HUDImage: Draws one picture of the HUD as imageDescPtr says: the part of the texture, where, the scale, the colour and the transparency.
void Draw_HUDImage(HUDImageDesc *imageDescPtr)
{
	int scaledWidth;
	int scaledHeight;

	if (imageDescPtr->Scale == ONE_FIXED)
	{
		scaledWidth = imageDescPtr->Width;
		scaledHeight = imageDescPtr->Height;
	}
	else
	{
		scaledWidth = MUL_FIXED(imageDescPtr->Scale, imageDescPtr->Width);
		scaledHeight = MUL_FIXED(imageDescPtr->Scale, imageDescPtr->Height);
	}

	VertexTag quadVertices[4];

	quadVertices[0].U = imageDescPtr->TopLeftU;
	quadVertices[0].V = imageDescPtr->TopLeftV;
	quadVertices[1].U = imageDescPtr->TopLeftU + imageDescPtr->Width;
	quadVertices[1].V = imageDescPtr->TopLeftV;
	quadVertices[2].U = imageDescPtr->TopLeftU + imageDescPtr->Width;
	quadVertices[2].V = imageDescPtr->TopLeftV + imageDescPtr->Height;
	quadVertices[3].U = imageDescPtr->TopLeftU;
	quadVertices[3].V = imageDescPtr->TopLeftV + imageDescPtr->Height;

	quadVertices[0].X = imageDescPtr->TopLeftX;
	quadVertices[0].Y = imageDescPtr->TopLeftY;
	quadVertices[1].X = imageDescPtr->TopLeftX + scaledWidth;
	quadVertices[1].Y = imageDescPtr->TopLeftY;
	quadVertices[2].X = imageDescPtr->TopLeftX + scaledWidth;
	quadVertices[2].Y = imageDescPtr->TopLeftY + scaledHeight;
	quadVertices[3].X = imageDescPtr->TopLeftX;
	quadVertices[3].Y = imageDescPtr->TopLeftY + scaledHeight;

	D3D_HUDQuad_Output(imageDescPtr->ImageNumber, quadVertices, RGBALIGHT_MAKE
		(
			imageDescPtr->Red,
			imageDescPtr->Green,
			imageDescPtr->Blue,
			imageDescPtr->Translucency
		),
		imageDescPtr->filterTexture	? FILTERING_BILINEAR_ON : FILTERING_BILINEAR_OFF);
}


// D3D_InitialiseMarineHUD: Loads the marine's HUD picture and places the blue bar, the motion tracker and its blips, and the HUD's size on this screen.
void D3D_InitialiseMarineHUD(void)
{
	/* set game mode: different though for multiplayer game */
	if (AvP.Network == I_No_Network)
	{
		cl_pszGameMode = "marine";
	}
	else
	{
		cl_pszGameMode = "multip";
	}

	/* load HUD gfx of correct resolution */
	{
		HUDImageNumber = Tex_CreateFromRIM("graphics/HUDs/Marine/MarineHUD.RIM");

		MotionTrackerHalfWidth   = 127/2;
		MotionTrackerTextureSize = 128;

		BlueBar.ImageNumber = HUDImageNumber;
		BlueBar.TopLeftX = ScreenDescriptorBlock.SDB_SafeZoneWidthOffset;//0; bjd
		BlueBar.TopLeftY = (ScreenDescriptorBlock.SDB_Height-40) - ScreenDescriptorBlock.SDB_SafeZoneHeightOffset;
		BlueBar.TopLeftU = 1;
		BlueBar.TopLeftV = 223;
		BlueBar.Red   = 255;
		BlueBar.Green = 255;
		BlueBar.Blue  = 255;

		BlueBar.Height = BLUE_BAR_HEIGHT;
		BlueBar.Width  = BLUE_BAR_WIDTH;

		/* motion tracker blips */
		MT_BlipHeight = 12;
		MT_BlipWidth  = 12;

		/* load in sfx */
		SpecialFXImageNumber = Tex_CreateFromRIM("graphics/Common/partclfx.RIM", kEffectsSheetCell);
	}

	/* centre of motion tracker */
	MotionTrackerCentreY = BlueBar.TopLeftY;
	MotionTrackerCentreX = BlueBar.TopLeftX + (BlueBar.Width/2);

	// How big the HUD is drawn on this screen. See HUD_FollowTheScreen, below.
	HUD_FollowTheScreen(true);

	#if UseGadgets
//	MotionTrackerGadget::SetCentre(r2pos(100,100));
	#endif
}

// Works out how big the HUD is drawn, from the screen's height and the HUD size the player chose (the rules are in hud_scale.h), and
// gives it to the game's two numbers for it: HUDScaleFactor, for the health, ammo, gunsight, the M79's list, the Predator's symbols and
// the alien's bar, and MotionTrackerScale, for the motion tracker. They have always been the same number.
//
// In 1999 these were worked out once, when a level started, and only the marine's HUD set HUDScaleFactor, so the Predator worked out
// its own. Now every species gets them: a level's start asks with evenIfUnchanged true (here, and StartGame in game.cpp), and MaintainHUD
// asks on every frame with it false. Asked with false, nothing changes unless the screen's size or the HUD size has, so a new screen
// size or HUD size shows from the next frame, and the debug build's MOTIONTRACKERSCALE command (gamevars.cpp) still holds until then.
//
// Each time the screen's size or the HUD size is new, the log says so, with the scale, in one line such as "HUD: 1920x1080 at 100% of
// the usual size, scale 138240". So a tester's marked picture (the F2 key), or a report, can say what size the HUD was drawn at.
void HUD_FollowTheScreen(bool evenIfUnchanged)
{
	static int widthBefore = -1;
	static int heightBefore = -1;
	static int sizeBefore = -1;

	int const width = ScreenDescriptorBlock.SDB_Width;
	int const height = ScreenDescriptorBlock.SDB_Height;
	int const size = ViewSettings_HUDSize();
	bool const somethingIsNew = width != widthBefore || height != heightBefore || size != sizeBefore;

	if (!evenIfUnchanged && !somethingIsNew)
	{
		return;
	}

	widthBefore = width;
	heightBefore = height;
	sizeBefore = size;

	HUDScaleFactor = HUDScale_ForScreen(height, size);
	MotionTrackerScale = HUDScaleFactor;

	if (somethingIsNew)
	{
		LogString("HUD: " + std::to_string(width) + "x" + std::to_string(height) + " at " + std::to_string(size) + "% of the usual size, scale " + std::to_string(HUDScaleFactor));
	}
}

// LoadCommonTextures: Loads the pictures every species' HUD needs: the species' own, the fonts, the effects picture, the clouds, the burning picture and the level's water picture.
void LoadCommonTextures(void)
{
	if (AvP.Network == I_No_Network)
	{
		switch (AvP.PlayerType)
		{
			case I_Predator:
			{
				PredatorNumbersImageNumber = Tex_CreateFromRIM("graphics/HUDs/Predator/prednumbers.RIM");
				StaticImageNumber = Tex_CreateFromRIM("graphics/Common/static.RIM");
				break;
			}
			case I_Alien:
			{
				AlienTongueImageNumber = Tex_CreateFromRIM("graphics/HUDs/Alien/AlienTongue.RIM");
				break;
			}
			case I_Marine:
			{
				StaticImageNumber = Tex_CreateFromRIM("graphics/Common/static.RIM");
				break;
			}
			default:
				break;
		}
	}
	else
	{
		PredatorNumbersImageNumber = Tex_CreateFromRIM("graphics/HUDs/Predator/prednumbers.RIM");
		StaticImageNumber          = Tex_CreateFromRIM("graphics/Common/static.RIM");
		AlienTongueImageNumber     = Tex_CreateFromRIM("graphics/HUDs/Alien/AlienTongue.RIM");
	}
	
	HUDFontsImageNumber  = Tex_CreateFromRIM("graphics/Common/HUDfonts.RIM");
	SpecialFXImageNumber = Tex_CreateFromRIM("graphics/Common/partclfx.RIM", kEffectsSheetCell);
	CloudyImageNumber    = Tex_CreateFromRIM("graphics/Common/cloudy.RIM");
	// THE SKY'S CLOUDS (d3d_hud.h): AvPx's own, the game's folder's copy, else the editor's own (THE SECOND FOLDER, planet_picture.h)
	{
		AvPxPictureFile const clouds = AvPxPictures_Where(kSkyCloudsFile);
		// opened by its path (the editor's copy is a whole one), named and said by its own name: the log never holds the editor's folder
		std::string const said = std::string(kSkyCloudsFile) + (clouds.editorsOwn ? kAvPxPicturesEditorsOwn : "");
		SkyCloudsImageNumber = Tex_CreateFromRIMAt(clouds.path, kSkyCloudsFile, said);
		skyCloudsAreEditorsOwn = clouds.editorsOwn;
	}
	BurningImageNumber   = Tex_CreateFromRIM("graphics/Common/burn.RIM");

	if (!strcmp(LevelName,"invasion_a"))
	{
		ChromeImageNumber = Tex_CreateFromRIM("graphics/Envrnmts/Invasion/water2.RIM");
		WaterShaftImageNumber = Tex_CreateFromRIM("graphics/Envrnmts/Invasion/water-shaft.RIM");
	}
	else if (!strcmp(LevelName,"genshd1"))
	{
		WaterShaftImageNumber = Tex_CreateFromRIM("graphics/Envrnmts/GenShd1/colonywater.RIM");
	}
	else if (!strcmp(LevelName,"fall") || !strcmp(LevelName,"fall_m"))
	{
		ChromeImageNumber = Tex_CreateFromRIM("graphics/Envrnmts/fall/stream_water.RIM");
	}
	else if (!strcmp(LevelName,"derelict"))
	{
		ChromeImageNumber = Tex_CreateFromRIM("graphics/Envrnmts/Derelict/water.RIM");
	}
}

// AvPx's built-in stock water pictures (avpx_data.h; 2026-11-29): the five the stock water above loads, by the same fixed paths. A
// level's AVPXWATR or AVPXFALL record picks one by number (stock_water, 1 to 5), never by a name, so no file is opened by a name a level gives
static char const *const kAvPxStockWater[5] = {
	"graphics/Envrnmts/fall/stream_water.RIM",
	"graphics/Envrnmts/Invasion/water2.RIM",
	"graphics/Envrnmts/Invasion/water-shaft.RIM",
	"graphics/Envrnmts/Derelict/water.RIM",
	"graphics/Envrnmts/GenShd1/colonywater.RIM",
};
// Whether each of AvPx's five stock water pictures has been made (loaded) yet.
static bool avpxStockMade[5] = { false, false, false, false, false };
// The texture of each of AvPx's five stock water pictures, once made.
static texID_t avpxStockImage[5];

// AvPxStockWater_Name: Gives the file name of AvPx's stock water number stock (1 to 5), or an empty word for another number.
char const *AvPxStockWater_Name(int stock)
{
	return stock >= 1 && stock <= 5 ? kAvPxStockWater[stock - 1] : "";
}

// AvPxStockWater_Picture: Gives the texture of AvPx's stock water number stock (1 to 5), made the first time it is asked for, or -1 if there is none.
int AvPxStockWater_Picture(int stock)
{
	if (stock < 1 || stock > 5)
	{
		return -1;
	}

	if (!avpxStockMade[stock - 1])
	{
		avpxStockImage[stock - 1] = Tex_CreateFromRIM(kAvPxStockWater[stock - 1]);
		avpxStockMade[stock - 1] = true;
	}

	return avpxStockImage[stock - 1] == MISSING_TEXTURE ? -1 : (int)avpxStockImage[stock - 1];
}

// AvPxStockWater_Release: Lets go of the stock water pictures that were made.
void AvPxStockWater_Release()
{
	for (int i = 0; i < 5; i++)
	{
		if (avpxStockMade[i])
		{
			Tex_Release(avpxStockImage[i]);   // nothing happens if the stock water itself let go of it already (Tex_Release)
			avpxStockMade[i] = false;
		}
	}
}

// YClipMotionTrackerVertices: Cuts the line between two corners of the motion tracker's picture off where it crosses the top of the screen (row 0), moving the corner that is outside and what it reads of the picture with it.
void YClipMotionTrackerVertices(struct VertexTag *v1, struct VertexTag *v2)
{
	char vertex1Inside=0,vertex2Inside=0;

	if (v1->Y<0) vertex1Inside = 1;
	if (v2->Y<0) vertex2Inside = 1;

	/* if both vertices inside clip region no clipping required */
	if (vertex1Inside && vertex2Inside) return;

	/* if both vertices outside clip region no action required 
	(the other lines will be clipped) */
	if (!vertex1Inside && !vertex2Inside) return;

	/* okay, let's clip */
	if (vertex1Inside)
	{
		int lambda = DIV_FIXED(v1->Y,v2->Y - v1->Y);

		v2->X = v1->X - MUL_FIXED(v2->X - v1->X,lambda);
		v2->Y=0;

		v2->U = v1->U - MUL_FIXED(v2->U - v1->U,lambda);
		v2->V = v1->V - MUL_FIXED(v2->V - v1->V,lambda);
	}
	else
	{
		int lambda = DIV_FIXED(v2->Y,v1->Y - v2->Y);

		v1->X = v2->X - MUL_FIXED(v1->X - v2->X,lambda);
		v1->Y=0;

		v1->U = v2->U - MUL_FIXED(v1->U - v2->U,lambda);
		v1->V = v2->V - MUL_FIXED(v1->V - v2->V,lambda);
	}
}

// D3D_BLTMotionTrackerToHUD: Draws the marine's motion tracker: its picture, cut off at the top of the screen and shown through the scan line's size, the blue bar, and the distance of the nearest contact as four digits.
void D3D_BLTMotionTrackerToHUD(int scanLineSize)
{
	MotionTrackerCentreY = BlueBar.TopLeftY;
	MotionTrackerCentreX = BlueBar.TopLeftX+MUL_FIXED(MotionTrackerScale, (BlueBar.Width/2));

	int motionTrackerScaledHalfWidth = MUL_FIXED(MotionTrackerScale*3, MotionTrackerHalfWidth/2);

	int angle = 4095 - Player->ObEuler.EulerY;

	int widthCos = MUL_FIXED(motionTrackerScaledHalfWidth, GetCos(angle & wrap360));
	int widthSin = MUL_FIXED(motionTrackerScaledHalfWidth, GetSin(angle & wrap360));

	/* I've put these -1s in here to help clipping 45 degree cases,
	where two vertices can end up around the clipping line of Y=0 */

	VertexTag quadVertices[4];

	// top left
	quadVertices[0].X = (-widthCos - (-widthSin));
	quadVertices[0].Y = (-widthSin + (-widthCos)) -1;
	quadVertices[0].U = 1;
	quadVertices[0].V = 1;
	
	// top right
	quadVertices[1].X = (widthCos - (-widthSin));
	quadVertices[1].Y = (widthSin + (-widthCos)) -1;
	quadVertices[1].U = 1 + MotionTrackerTextureSize;
	quadVertices[1].V = 1;

	// bottom right
	quadVertices[2].X = (widthCos - widthSin);
	quadVertices[2].Y = (widthSin + widthCos) -1;
	quadVertices[2].U = 1 + MotionTrackerTextureSize;
	quadVertices[2].V = 1 + MotionTrackerTextureSize;

	// bottom left
	quadVertices[3].X = ((-widthCos) - widthSin);
	quadVertices[3].Y = ((-widthSin) + widthCos) -1;
	quadVertices[3].U = 1;
	quadVertices[3].V = 1 + MotionTrackerTextureSize;

	/* clip to Y<=0 */
	YClipMotionTrackerVertices(&quadVertices[0], &quadVertices[1]);
	YClipMotionTrackerVertices(&quadVertices[1], &quadVertices[2]);
	YClipMotionTrackerVertices(&quadVertices[2], &quadVertices[3]);
	YClipMotionTrackerVertices(&quadVertices[3], &quadVertices[0]);

	/* translate into screen coords */
	quadVertices[0].X += MotionTrackerCentreX;
	quadVertices[1].X += MotionTrackerCentreX;
	quadVertices[2].X += MotionTrackerCentreX;
	quadVertices[3].X += MotionTrackerCentreX;
	quadVertices[0].Y += MotionTrackerCentreY;
	quadVertices[1].Y += MotionTrackerCentreY;
	quadVertices[2].Y += MotionTrackerCentreY;
	quadVertices[3].Y += MotionTrackerCentreY;
	
	/* dodgy offset 'cos I'm not x clipping */
	if (quadVertices[0].X==-1) quadVertices[0].X = 0;
	if (quadVertices[1].X==-1) quadVertices[1].X = 0;
	if (quadVertices[2].X==-1) quadVertices[2].X = 0;
	if (quadVertices[3].X==-1) quadVertices[3].X = 0;

	/* check u & v are >0 */
	if (quadVertices[0].V<0) quadVertices[0].V = 0;
	if (quadVertices[1].V<0) quadVertices[1].V = 0;
	if (quadVertices[2].V<0) quadVertices[2].V = 0;
	if (quadVertices[3].V<0) quadVertices[3].V = 0;

	if (quadVertices[0].U<0) quadVertices[0].U = 0;
	if (quadVertices[1].U<0) quadVertices[1].U = 0;
	if (quadVertices[2].U<0) quadVertices[2].U = 0;
	if (quadVertices[3].U<0) quadVertices[3].U = 0;

	D3D_HUDQuad_Output
	(
		HUDImageNumber, 
		quadVertices,
		RGBALIGHT_MAKE(255,255,255,HUDTranslucencyLevel),
		FILTERING_BILINEAR_ON
	);

	{
		HUDImageDesc imageDesc;

		imageDesc.ImageNumber = HUDImageNumber;
		imageDesc.Scale = MUL_FIXED(MotionTrackerScale*3, scanLineSize/2);
		imageDesc.TopLeftX = MotionTrackerCentreX - MUL_FIXED(motionTrackerScaledHalfWidth, scanLineSize);
		imageDesc.TopLeftY = MotionTrackerCentreY - MUL_FIXED(motionTrackerScaledHalfWidth, scanLineSize);
		imageDesc.TopLeftU = 1;
		imageDesc.TopLeftV = 132;
		imageDesc.Height = 64;
		imageDesc.Width  = 128;
		imageDesc.Red    = 255;
		imageDesc.Green  = 255;
		imageDesc.Blue   = 255;
		imageDesc.Translucency  = HUDTranslucencyLevel;
		imageDesc.filterTexture = TRUE;

		Draw_HUDImage(&imageDesc);
	}

	/* KJL 16:14:29 30/01/98 - draw bottom bar of MT */
	BlueBar.TopLeftY = (ScreenDescriptorBlock.SDB_Height - ScreenDescriptorBlock.SDB_SafeZoneHeightOffset) - MUL_FIXED(MotionTrackerScale, 40);
	BlueBar.Translucency = HUDTranslucencyLevel;
	BlueBar.Scale = MotionTrackerScale;
	Draw_HUDImage(&BlueBar);
	
	D3D_BLTDigitToHUD(ValueOfHUDDigit[MARINE_HUD_MOTIONTRACKER_UNITS],      17, -4, MARINE_HUD_FONT_MT_SMALL);
	D3D_BLTDigitToHUD(ValueOfHUDDigit[MARINE_HUD_MOTIONTRACKER_TENS],        9, -4, MARINE_HUD_FONT_MT_SMALL);
	D3D_BLTDigitToHUD(ValueOfHUDDigit[MARINE_HUD_MOTIONTRACKER_HUNDREDS],   -9, -4, MARINE_HUD_FONT_MT_BIG);
	D3D_BLTDigitToHUD(ValueOfHUDDigit[MARINE_HUD_MOTIONTRACKER_THOUSANDS], -25, -4, MARINE_HUD_FONT_MT_BIG);
}


// D3D_BLTMotionTrackerBlipToHUD: Draws one blip of the motion tracker at x and y from its centre; a brighter blip is more solid, and one that falls partly off the left of the screen is clipped.
void D3D_BLTMotionTrackerBlipToHUD(int x, int y, int brightness)
{
	HUDImageDesc imageDesc;

	int motionTrackerScaledHalfWidth = MUL_FIXED(MotionTrackerScale*3, MotionTrackerHalfWidth/2);

	GLOBALASSERT(brightness<=65536);
	
	int frame = (brightness*5)/65537;
	GLOBALASSERT(frame>=0 && frame<5);
	
	frame = 4 - frame; // frames bloody wrong way round
	imageDesc.ImageNumber = HUDImageNumber;
	imageDesc.Scale = MUL_FIXED(MotionTrackerScale*3,(brightness+ONE_FIXED)/4);
	imageDesc.TopLeftX = MotionTrackerCentreX - MUL_FIXED(MT_BlipWidth/2,imageDesc.Scale) + MUL_FIXED(x,motionTrackerScaledHalfWidth);
	imageDesc.TopLeftY = MotionTrackerCentreY - MUL_FIXED(MT_BlipHeight/2,imageDesc.Scale) - MUL_FIXED(y,motionTrackerScaledHalfWidth);
	imageDesc.TopLeftU = 227;
	imageDesc.TopLeftV = 187;
	imageDesc.Height = MT_BlipHeight;
	imageDesc.Width = MT_BlipWidth;

	int trans = MUL_FIXED(brightness*2, HUDTranslucencyLevel);
	if (trans > 255)
		trans = 255;
	imageDesc.Translucency = trans;

	imageDesc.Red = 255;
	imageDesc.Green = 255;
	imageDesc.Blue = 255;
	imageDesc.filterTexture = TRUE;

	if (imageDesc.TopLeftX < 0) /* then we need to clip */
	{
		imageDesc.Width += imageDesc.TopLeftX;
		imageDesc.TopLeftU -= imageDesc.TopLeftX;
		imageDesc.TopLeftX = 0;
	}

	Draw_HUDImage(&imageDesc);
}

// D3D_BlitWhiteChar: Draws one character at x and y in white with the menu font; a space draws nothing.
extern void D3D_BlitWhiteChar(int x, int y, unsigned char c)
{
	HUDImageDesc imageDesc;
	
//	if (c>='a' && c<='z') c-='a'-'A';

//	if (c<' ' || c>'_') return;
	if (c==' ') return;

	imageDesc.ImageNumber = AAFontImageNumber;

	imageDesc.TopLeftX = x;
	imageDesc.TopLeftY = y;
	imageDesc.TopLeftU = 1+((c-32)&15)*16;
	imageDesc.TopLeftV = 1+((c-32)>>4)*16;
	imageDesc.Height = 15;
	imageDesc.Width = 15;

	imageDesc.Scale = ONE_FIXED;
	imageDesc.Translucency = 255;
	imageDesc.Red = 255;
	imageDesc.Green = 255;
	imageDesc.Blue = 255;
	imageDesc.filterTexture = FALSE;

	Draw_HUDImage(&imageDesc);
}

// D3D_DrawHUDFontCharacter: Draws one character of the HUD's font, as the description charDescPtr says: which character, where, and its colour and transparency.
void D3D_DrawHUDFontCharacter(HUDCharDesc *charDescPtr)
{
	HUDImageDesc imageDesc;

//	if (charDescPtr->Character<' ' || charDescPtr->Character>'_') return;
	if (charDescPtr->Character == ' ') return;

	imageDesc.ImageNumber = AAFontImageNumber;

	imageDesc.TopLeftX = charDescPtr->X-1;
	imageDesc.TopLeftY = charDescPtr->Y-1;
	imageDesc.TopLeftU = 0+((charDescPtr->Character-32)&15)*16;
	imageDesc.TopLeftV = 0+((charDescPtr->Character-32)>>4)*16;
	imageDesc.Height = HUD_FONT_HEIGHT+2;
	imageDesc.Width = HUD_FONT_WIDTH+2;

	imageDesc.Scale = ONE_FIXED;
	imageDesc.Translucency = charDescPtr->Alpha;
	imageDesc.Red = charDescPtr->Red;
	imageDesc.Green = charDescPtr->Green;
	imageDesc.Blue = charDescPtr->Blue;
	imageDesc.filterTexture = FALSE;

	Draw_HUDImage(&imageDesc);
}

// D3D_DrawHUDDigit: Draws one numeral of the marine's or alien's HUD, as the description charDescPtr says.
void D3D_DrawHUDDigit(HUDCharDesc *charDescPtr)
{
	HUDImageDesc imageDesc;

	imageDesc.ImageNumber = HUDFontsImageNumber;

	imageDesc.TopLeftX = charDescPtr->X;
	imageDesc.TopLeftY = charDescPtr->Y;

	if (charDescPtr->Character<8)
	{
		imageDesc.TopLeftU = 1+(charDescPtr->Character)*16;
		imageDesc.TopLeftV = 81;
	}
	else
	{
		imageDesc.TopLeftU = 1+(charDescPtr->Character-8)*16;
		imageDesc.TopLeftV = 81+24;
	}

	imageDesc.Height = HUD_DIGITAL_NUMBERS_HEIGHT;
	imageDesc.Width = HUD_DIGITAL_NUMBERS_WIDTH;
	imageDesc.Scale = ONE_FIXED;
	imageDesc.Translucency = charDescPtr->Alpha;
	imageDesc.Red = charDescPtr->Red;
	imageDesc.Green = charDescPtr->Green;
	imageDesc.Blue = charDescPtr->Blue;
	imageDesc.filterTexture = FALSE;

	Draw_HUDImage(&imageDesc);
}

// D3D_DrawHUDPredatorDigit: Draws one numeral or symbol of the predator's HUD, at the scale given, on the left or right of the screen by where charDescPtr is.
void D3D_DrawHUDPredatorDigit(HUDCharDesc *charDescPtr, int scale)
{
	HUDImageDesc imageDesc;

	imageDesc.ImageNumber = PredatorNumbersImageNumber;

	/* bjd - 24/11/08 - this function draws the red and blue predator energy bars
	** the red bar is on the left side of the screen, the blue on the right
	** both bars are the same distance down from the top of the screen (same y co-ord)
	** for tvs, need to add some distance from top to move into tv safe zone and then 
	** need to add or remove space depending on which side of screen the energy bar is on */
	
	/* if x is in the first half of screen, its the red bar..offset towards centre of screen */
	if (charDescPtr->X <= ScreenDescriptorBlock.SDB_Width / 2)
	{
		imageDesc.TopLeftX = charDescPtr->X + ScreenDescriptorBlock.SDB_SafeZoneWidthOffset;
	}
	/* we're on the right side of the screen, minus some offset to move us back left a bit */
	else
	{
		imageDesc.TopLeftX = charDescPtr->X - ScreenDescriptorBlock.SDB_SafeZoneWidthOffset;
	}

	/* y will be the same for both bars, need to add some offset */
	imageDesc.TopLeftY = charDescPtr->Y + ScreenDescriptorBlock.SDB_SafeZoneWidthOffset;

//	imageDesc.TopLeftX = charDescPtr->X;
//	imageDesc.TopLeftY = charDescPtr->Y;

	if (charDescPtr->Character<5)
	{
		imageDesc.TopLeftU = (charDescPtr->Character)*51;
		imageDesc.TopLeftV = 1;
	}
	else
	{
		imageDesc.TopLeftU = (charDescPtr->Character-5)*51;
		imageDesc.TopLeftV = 52;
	}

	imageDesc.Height = 50;
	imageDesc.Width = 50;
	imageDesc.Scale = scale;
	imageDesc.Translucency = charDescPtr->Alpha;
	imageDesc.Red = charDescPtr->Red;
	imageDesc.Green = charDescPtr->Green;
	imageDesc.Blue = charDescPtr->Blue;
	imageDesc.filterTexture = TRUE;

	Draw_HUDImage(&imageDesc);
}

// D3D_BLTDigitToHUD: Draws one digit of a HUD number in the font given, at x and y (a negative x counts from the right of the screen).
void D3D_BLTDigitToHUD(char digit, int x, int y, int font)
{
	HUDImageDesc imageDesc;
	struct HUDFontDescTag *FontDescPtr;
	int gfxID;

	switch (font)
	{
		case MARINE_HUD_FONT_MT_SMALL:
		case MARINE_HUD_FONT_MT_BIG:
		{
			gfxID = MARINE_HUD_GFX_TRACKERFONT;
			imageDesc.Scale = MotionTrackerScale;
			x = MUL_FIXED(x, MotionTrackerScale) + MotionTrackerCentreX;
			y = MUL_FIXED(y, MotionTrackerScale) + MotionTrackerCentreY;
			break;
		}
		case MARINE_HUD_FONT_RED:
		case MARINE_HUD_FONT_BLUE:
		{
			if (x<0) x+=ScreenDescriptorBlock.SDB_Width;
			gfxID = MARINE_HUD_GFX_NUMERALS;
			imageDesc.Scale=ONE_FIXED;
			break;
		}
		case ALIEN_HUD_FONT:
		{
			gfxID = ALIEN_HUD_GFX_NUMBERS;
			imageDesc.Scale=ONE_FIXED;
			break;
		}
		default:
			LOCALASSERT(0);
			break;
	}

	FontDescPtr = &HUDFontDesc[font];

	imageDesc.ImageNumber = HUDImageNumber;
	imageDesc.TopLeftX = x;
	imageDesc.TopLeftY = y;
	imageDesc.TopLeftU = FontDescPtr->XOffset;
	imageDesc.TopLeftV = digit*(FontDescPtr->Height+1)+1;
	
	imageDesc.Height = FontDescPtr->Height;
	imageDesc.Width = FontDescPtr->Width;
	imageDesc.Translucency = HUDTranslucencyLevel;
	imageDesc.Red = 255;
	imageDesc.Green = 255;
	imageDesc.Blue = 255;
	imageDesc.filterTexture = FALSE;

	Draw_HUDImage(&imageDesc);
}

// D3D_BLTGunSightToHUD: Draws a gunsight of the shape given, centred on screenX and screenY, at the size of the HUD.
void D3D_BLTGunSightToHUD(int screenX, int screenY, enum GUNSIGHT_SHAPE gunsightShape)
{
	HUDImageDesc imageDesc;
	int gunsightSize=13;

	// The gunsight is drawn at the HUD's size, as the rest of the HUD is, and centred on where it points. Draw_HUDImage makes it this big
	// on the screen, with the same sum: 13 pixels at a scale of 1, 26 at 2.
	int const sizeOnTheScreen = MUL_FIXED(HUDScaleFactor, gunsightSize);

	screenX = (screenX-(sizeOnTheScreen/2));
	screenY = (screenY-(sizeOnTheScreen/2));

	imageDesc.ImageNumber = HUDImageNumber;
	imageDesc.TopLeftX = screenX;
	imageDesc.TopLeftY = screenY;
	imageDesc.TopLeftU = 227;
	imageDesc.TopLeftV = 131+(gunsightShape*(gunsightSize+1));
	imageDesc.Height = gunsightSize;
	imageDesc.Width  = gunsightSize;
	imageDesc.Scale  = HUDScaleFactor;
	imageDesc.Translucency = 128;
	imageDesc.Red = 255;
	imageDesc.Green = 255;
	imageDesc.Blue = 255;
	imageDesc.filterTexture = FALSE;

	Draw_HUDImage(&imageDesc);
}

// Puts a quad's four corners on the corners of a bar, leaving where it reads its picture from as it is. The bar's top is moved up by the
// safe zone, as the game always did for this bar (it used the width's safe zone, and both are 0 on a PC).
static void PutQuadOnBar(struct VertexTag *quadVertices, const HUDBar &bar)
{
	int const left = bar.left;
	int const top = bar.top - ScreenDescriptorBlock.SDB_SafeZoneWidthOffset;

	quadVertices[0].X = left;
	quadVertices[0].Y = top;
	quadVertices[1].X = left + bar.length;
	quadVertices[1].Y = top;
	quadVertices[2].X = left + bar.length;
	quadVertices[2].Y = top + bar.thickness;
	quadVertices[3].X = left;
	quadVertices[3].Y = top + bar.thickness;
}

// Render_HealthAndArmour: Draws the health and the armour: for the marine as numbers with their words, for the alien as its health bar (a blue bar with a white one on it, shorter as its health goes down).
void Render_HealthAndArmour(unsigned int health, unsigned int armour)
{
	unsigned int healthColour;
	unsigned int armourColour;

	if (AvP.PlayerType == I_Marine)
	{
		int xCentre = MUL_FIXED(HUDLayout_RightmostTextCentre, HUDScaleFactor)+ScreenDescriptorBlock.SDB_Width - ScreenDescriptorBlock.SDB_SafeZoneWidthOffset;
		healthColour = HUDLayout_Colour_MarineGreen;
		armourColour = HUDLayout_Colour_MarineGreen;

		D3D_RenderHUDString_Centred
		(
			GetTextString(TEXTSTRING_INGAME_HEALTH),
			xCentre,
			MUL_FIXED(HUDLayout_Health_TopY,HUDScaleFactor) + ScreenDescriptorBlock.SDB_SafeZoneWidthOffset,
			HUDLayout_Colour_BrightWhite
		);
		D3D_RenderHUDNumber_Centred
		(
			health,
			xCentre,
			MUL_FIXED(HUDLayout_Health_TopY+HUDLayout_Linespacing,HUDScaleFactor) + ScreenDescriptorBlock.SDB_SafeZoneWidthOffset,
			healthColour
		);
		D3D_RenderHUDString_Centred
		(
			GetTextString(TEXTSTRING_INGAME_ARMOUR),
			xCentre,
			MUL_FIXED(HUDLayout_Armour_TopY,HUDScaleFactor) + ScreenDescriptorBlock.SDB_SafeZoneWidthOffset,
			HUDLayout_Colour_BrightWhite
		);
		D3D_RenderHUDNumber_Centred
		(
			armour,
			xCentre,
			MUL_FIXED(HUDLayout_Armour_TopY+HUDLayout_Linespacing,HUDScaleFactor) + ScreenDescriptorBlock.SDB_SafeZoneWidthOffset,
			armourColour
		);
	}
	else
	{
		if (health > 100)
		{
			healthColour = HUDLayout_Colour_BrightWhite;
		}
		else
		{
			int r = ((health)*128)/100;
			healthColour = 0xff000000 + ((128-r)<<16) + (r<<8);
		}
		if (armour>100)
		{
			armourColour = HUDLayout_Colour_BrightWhite;
		}
		else
		{
			int r = ((armour)*128)/100;
			armourColour = 0xff000000 + ((128-r)<<16) + (r<<8);
		}

		{
			struct VertexTag quadVertices[4];

			quadVertices[0].U = 8;
			quadVertices[0].V = 5;

			quadVertices[1].U = 57;//255;
			quadVertices[1].V = 5;

			quadVertices[2].U = 57;//255;
			quadVertices[2].V = 55;//255;

			quadVertices[3].U = 8;
			quadVertices[3].V = 55;//255;

			// The alien's health is a blue bar at the bottom of the screen, and on top of it a white one half as long. Where each goes, and how
			// they shrink as health goes down, is worked out in hud_scale.cpp (HUDAlienBar_Place).
			PutQuadOnBar(quadVertices, HUDAlienBar_Place(ScreenDescriptorBlock.SDB_Width, ScreenDescriptorBlock.SDB_Height, HUDScaleFactor, health));
			D3D_HUDQuad_Output(SpecialFXImageNumber, quadVertices, 0xff003fff, FILTERING_BILINEAR_ON);

			PutQuadOnBar(quadVertices, HUDAlienBar_Place(ScreenDescriptorBlock.SDB_Width, ScreenDescriptorBlock.SDB_Height, HUDScaleFactor, health / 2));
			D3D_HUDQuad_Output(SpecialFXImageNumber, quadVertices, 0xffffffff, FILTERING_BILINEAR_ON);
		}
	}
}

// Render_MarineAmmo: Draws the marine's ammunition panel: the words and numbers for the magazines, the rounds and, when there are some, the second weapon's rounds.
void Render_MarineAmmo(enum TEXTSTRING_ID ammoText, enum TEXTSTRING_ID magazinesText, unsigned int magazines, enum TEXTSTRING_ID roundsText, unsigned int rounds, int primaryAmmo)
{
	int xCentre = (MUL_FIXED(HUDLayout_RightmostTextCentre, HUDScaleFactor) + ScreenDescriptorBlock.SDB_Width) - ScreenDescriptorBlock.SDB_SafeZoneWidthOffset;

	if (!primaryAmmo) {
		xCentre += MUL_FIXED(HUDScaleFactor, HUDLayout_RightmostTextCentre * 2);
	}

	D3D_RenderHUDString_Centred
	(
		GetTextString(ammoText),
		xCentre,
		(ScreenDescriptorBlock.SDB_Height - MUL_FIXED(HUDScaleFactor,HUDLayout_AmmoDesc_TopY))  - ScreenDescriptorBlock.SDB_SafeZoneWidthOffset,
		HUDLayout_Colour_BrightWhite
	);
	D3D_RenderHUDString_Centred
	(
		GetTextString(magazinesText),
		xCentre,
		(ScreenDescriptorBlock.SDB_Height - MUL_FIXED(HUDScaleFactor, HUDLayout_Magazines_TopY)) - ScreenDescriptorBlock.SDB_SafeZoneWidthOffset,
		HUDLayout_Colour_BrightWhite
	);
	D3D_RenderHUDNumber_Centred
	(
		magazines,
		xCentre,
		(ScreenDescriptorBlock.SDB_Height - MUL_FIXED(HUDScaleFactor,HUDLayout_Magazines_TopY - HUDLayout_Linespacing)) - ScreenDescriptorBlock.SDB_SafeZoneWidthOffset,
		HUDLayout_Colour_MarineRed
	);
	D3D_RenderHUDString_Centred
	(
		GetTextString(roundsText),
		xCentre,
		(ScreenDescriptorBlock.SDB_Height - MUL_FIXED(HUDScaleFactor,HUDLayout_Rounds_TopY)) - ScreenDescriptorBlock.SDB_SafeZoneWidthOffset,
		HUDLayout_Colour_BrightWhite
	);
	D3D_RenderHUDNumber_Centred
	(
		rounds,
		xCentre,
		(ScreenDescriptorBlock.SDB_Height - MUL_FIXED(HUDScaleFactor,HUDLayout_Rounds_TopY - HUDLayout_Linespacing)) - ScreenDescriptorBlock.SDB_SafeZoneWidthOffset,
		HUDLayout_Colour_MarineRed
	);
}

