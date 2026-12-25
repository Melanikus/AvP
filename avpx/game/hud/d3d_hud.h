// Modified 2026-11-08 for the AvP port:
//   HUD_FollowTheScreen and HUDScaleFactor are here, for hud.cpp (HUD scale). Reported by Bobblen; follows Bobblen's avp-forever (commit a53f482), rewritten
#include "langenum.h"
#include "TextureManager.h"
#include "huddefs.h"   // GUNSIGHT_SHAPE (Modified 2026-12-15 for the AvP port: gcc refuses an enum named before it is declared, which Visual C++ lets through)
// Puts one quad of the HUD on the screen list: the texture, its four corners, the colour and the way it is filtered.
extern void D3D_HUDQuad_Output(texID_t textureID, struct VertexTag *quadVerticesPtr, uint32_t colour, enum FILTERING_MODE_ID filteringType);

// How see-through the HUD is, 0 (not drawn) to 255 (opaque). Nothing defines it, and nothing uses it.
extern int TransparencyLevelOfHUD;
/* takes values of 0 (not drawn) to 255 (opaque) */


// One corner of a HUD quad: where it is on the screen (X and Y) and what it reads of its picture (U and V).
struct VertexTag
{
	int X;
	int Y;
	int U;
	int V;
};

// The description of one picture of the HUD: its texture, the corner of the screen it goes to, the part of the texture it is cut from, its size and scale, whether it is filtered, and its colour and transparency.
typedef struct
{
	texID_t ImageNumber;

	int TopLeftX;
	int TopLeftY;
	
	int TopLeftU;
	int TopLeftV;

	int Width;
	int Height;

	fixed_t Scale;

	BOOL filterTexture;

	unsigned char Red;
	unsigned char Green;
	unsigned char Blue;
	unsigned char Translucency; /* 0 == invisible, 255 == opaque */

} HUDImageDesc;


// The description of one character of the HUD: which character, where it goes, and its colour and transparency.
typedef struct
{
	char Character;
	int X;
	int Y;

	unsigned char Red;
	unsigned char Green;
	unsigned char Blue;
	unsigned char Alpha;

} HUDCharDesc;

// The texture of the marine's HUD picture.
extern texID_t HUDImageNumber;
// The texture of the effects picture (particles, glows and the alien's health bar).
extern texID_t SpecialFXImageNumber;
// The texture of the smoke picture.
extern texID_t SmokyImageNumber;
// The texture of the water picture the level uses for its shiny surfaces.
extern texID_t ChromeImageNumber;
// The texture of the cloud picture the game has always had.
extern texID_t CloudyImageNumber;

// THE SKY'S CLOUDS (added 2026-12-14 for the AvP port): a level with no stars draws moving clouds (kshape.cpp RenderSky, and the sun pass's
// clouds in a lattice, pixel_lights.cpp). AvPx draws its own picture there, made for it (tools/rimpng tosky, sky_maker.h), by this one name of
// its own: nothing from a level or a player names it. The game's own cloudy.RIM keeps its other uses (mirrors, waterfalls, explosions, trails).
// If that file isn't there, the sky's clouds are the game's own cloudy.RIM, as before (2026-12-14). SkyCloudsPicture: the one to draw
char const kSkyCloudsFile[] = "graphics/AvPx/sky/clouds.rim";
extern texID_t SkyCloudsImageNumber;   // AvPx's own, or MISSING_TEXTURE when its file isn't there
// Gives the texture to draw the sky's clouds with: AvPx's own picture, or the game's cloud picture when that is not there.
texID_t SkyCloudsPicture();
char const *SkyClouds_From();          // in words, for the editor's state line: which picture the sky's clouds are
// The texture of the burning picture.
extern texID_t BurningImageNumber;
// The texture of the HUD's fonts.
extern texID_t HUDFontsImageNumber;
// The texture of the predator's vision change picture.
extern texID_t PredatorVisionChangeImageNumber;
// The texture of the numbers of the predator's HUD.
extern texID_t PredatorNumbersImageNumber;
// The texture of the picture of static.
extern texID_t StaticImageNumber;
// The texture of the alien's tongue picture.
extern texID_t AlienTongueImageNumber;
// The texture of the menu font's picture.
extern texID_t AAFontImageNumber;
// The texture of the water shaft's water picture.
extern texID_t WaterShaftImageNumber;

// How see-through the HUD is drawn, 0 (not drawn) to 255 (solid); the console variable of that name sets it.
extern signed int HUDTranslucencyLevel;

// Draws one character of the HUD's font, as the description charDescPtr says: which character, where, and its colour and transparency.
extern void D3D_DrawHUDFontCharacter(HUDCharDesc *charDescPtr);
// Draws one numeral of the marine's or alien's HUD, as the description charDescPtr says.
extern void D3D_DrawHUDDigit(HUDCharDesc *charDescPtr);
// Draws one blip of the motion tracker at x and y from its centre; a brighter blip is more solid, and one that falls partly off the left of the screen is clipped.
void D3D_BLTMotionTrackerBlipToHUD(int x, int y, int brightness);
// Draws a gunsight of the shape given, centred on screenX and screenY, at the size of the HUD.
void D3D_BLTGunSightToHUD(int screenX, int screenY, enum GUNSIGHT_SHAPE gunsightShape);
// Draws one numeral or symbol of the predator's HUD, at the scale given, on the left or right of the screen by where charDescPtr is.
void D3D_DrawHUDPredatorDigit(HUDCharDesc *charDescPtr, int scale);
// Draws the marine's motion tracker: its picture, cut off at the top of the screen and shown through the scan line's size, the blue bar, and the distance of the nearest contact as four digits.
void D3D_BLTMotionTrackerToHUD(int scanLineSize);
// Draws one picture of the HUD as imageDescPtr says: the part of the texture, where, the scale, the colour and the transparency.
void Draw_HUDImage(HUDImageDesc *imageDescPtr);
// Draws one character at x and y in white with the menu font; a space draws nothing.
extern void D3D_BlitWhiteChar(int x, int y, unsigned char c);

// How big the HUD is drawn, in the game's fixed-point numbers, where 65536 means 1: HUD_FollowTheScreen sets it, for every species
extern fixed_t HUDScaleFactor;

// Works out how big the HUD is drawn, for the screen as it is now and the HUD size the player chose (see d3d_hud.cpp). A level's start asks
// with evenIfUnchanged true, and MaintainHUD asks with it false on every frame, which changes nothing unless the screen or the size has.
void HUD_FollowTheScreen(bool evenIfUnchanged);

/* KJL 17:55:48 18/04/98 - called by HUD.c */
extern void Render_HealthAndArmour(unsigned int health, unsigned int armour);
// Draws the marine's ammunition panel: the words and numbers for the magazines, the rounds and, when there are some, the second weapon's rounds.
extern void Render_MarineAmmo(enum TEXTSTRING_ID ammoText, enum TEXTSTRING_ID magazinesText, unsigned int magazines, enum TEXTSTRING_ID roundsText, unsigned int rounds, int primaryAmmo);
