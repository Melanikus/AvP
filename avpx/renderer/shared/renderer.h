// Copyright (C) 2010 Barry Duncan. All Rights Reserved.
// The original author of this code can be contacted at: bduncan22@hotmail.com

// Redistribution and use in source and binary forms, with or without
// modification, are permitted provided that the following conditions are met:
//
// 1. Redistributions of source code must retain the above copyright notice,
//    this list of conditions and the following disclaimer.
//
// 2. Redistributions in binary form must reproduce the above copyright notice,
//    this list of conditions and the following disclaimer in the documentation
//    and/or other materials provided with the distribution.
//
// THIS SOFTWARE IS PROVIDED ``AS IS'' AND ANY EXPRESS OR IMPLIED WARRANTIES,
// INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND
// FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE
// DEVELOPERS AND CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
// SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
// PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
// OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
// WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
// OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
// ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

// Modified 2026-11-05 for the AvP port:
//   a square picture with all its smaller copies
// Modified 2026-11-03 for the AvP port:
//   removed the line that pulled in the Xbox header, because the Xbox port's folder was deleted
// Modified 2026-11-17 for the AvP port:
//   the level editor's missing pictures: R_SetEditorDrawPolylines, R_SetEditorCountMissingPictures, R_EditorMissingPictures
// Modified 2026-11-18 for the AvP port:
//   the level editor's polygon view distance: R_SetEditorFarPlane; Prefer .BMP over .RIM: R_SetEditorPreferBmp
// Modified 2026-11-19 for the AvP port:
//   the level editor's world lines: up to kEditorWorldLinesMost, 524288 (it was 4096)
// Modified 2026-11-21 for the AvP port:
//   the level editor's views for the live plot: R_SetEditorWorldLinesSlot, R_EditorFlushWorldWithLines, R_SetEditorFinalLinesSlot, R_EditorClearBox
// Modified 2026-12-09 for the AvP port:
//   the level editor's plain polygons painted white: R_SetEditorPlainWhite
// Modified 2026-12-11 for the AvP port:
//   the level editor's 3D view: R_SetEditorMainViewport refuses a box starting left of or above the window
// Modified 2026-12-15 for the AvP port:
//   takes only the renderer's names for its things (d3d9_handles.h), not all of Direct3D 9 (d3_func.h)
//   TextureUsage, TextureLock (from TextureManager.h) and SHADER_CONSTANT (from ShaderManager.h) are declared here, before the functions that
//   name them: gcc refuses an enum named before it is declared, which Visual C++ lets through
//   with no renderer picked for Direct3D 9, the build picks the renderer that draws nothing (USE_NULL_RENDERER, render_null_handles.h)

#ifndef _renderer_h_
#define _renderer_h_

#include <stdint.h>
#include <string>
#include <vector>
#include "renderStates.h"

// What a picture is for, which decides where it lives (TextureManager.h keeps the pictures)
enum TextureUsage
{
	TextureUsage_Normal,
	TextureUsage_Dynamic,

	// A PICTURE DRAWN INTO ON THE CARD (added 2026-11-23 for the level editor's live picker panes, R-INT-16; see TextureManager.h's notes): 32 bits a pixel only, it
	// lives on the card alone, so it is released for a reset of the device and made again after, as a Dynamic one is, and it is never locked (the card
	// draws into it; nothing is written into it from here)
	TextureUsage_RenderTarget
};

// How a picture is opened for writing: keeping what it had, or throwing it away (faster, for one written whole)
enum TextureLock
{
	TextureLock_Normal,
	TextureLock_Discard
};

// shader constant types (ShaderManager.h keeps the shaders)
enum SHADER_CONSTANT
{
	CONST_INT,
	CONST_FLOAT,
	CONST_VECTOR3,
	CONST_VECTOR4,
	CONST_MATRIX
	// etc etc
};

// R_USAGE: how a buffer is written: DYNAMIC, again and again; STATIC, seldom (Direct3D 9 keeps its own copy of it, across a device reset).
enum R_USAGE
{
	USAGE_DYNAMIC,
	USAGE_STATIC
};

// texID_t: a picture's number in the texture manager's list.
typedef size_t texID_t;
// effectID_t: an effect's number (a vertex and a pixel shader drawn together), kNullEffectID for none.
typedef int32_t effectID_t;
// shaderID_t: a shader's number in its pool.
typedef int32_t shaderID_t;

// forward declarations
class VertexBuffer;
class IndexBuffer;
class VertexDeclaration;
struct r_VertexShader;
struct r_PixelShader;
struct Texture;
struct AVPTEXTURE;

// The two pictures every renderer makes at its start: NO_TEXTURE, plain white, for what is drawn with no picture; MISSING_TEXTURE, for a picture
// that couldn't be found. (Modified 2026-12-15 for the AvP port: these five were in d3_func.h, so only files that took in Direct3D had them.)
extern texID_t NO_TEXTURE;
extern texID_t MISSING_TEXTURE;   // the stand-in for a picture that could not be found

// The screen's size: a share of its width or height in pixels, and its width
uint32_t XPercentToScreen(float percent);
// YPercentToScreen: a percent of the screen's height, in pixels.
uint32_t YPercentToScreen(float percent);
// R_GetScreenWidth: the screen's width in pixels.
uint32_t R_GetScreenWidth();

// R_BeginScene: starts a frame on the card; false when this frame must not be drawn.
bool R_BeginScene();
// R_EndScene: ends the frame's drawing on the card.
bool R_EndScene();

// texture functions
bool R_SetTexture            (uint32_t stage, texID_t textureID);
// R_UnsetTexture: forgets a picture on every stage the record says holds it.
void R_UnsetTexture          (texID_t textureID);
// R_ForgetTexture: the record of a stage says "not known", so the next R_SetTexture on it gives the card its picture.
void R_ForgetTexture         (uint32_t stage);
// R_LockTexture: opens a picture for writing, with its place and its row length.
bool R_LockTexture           (Texture &texture, uint8_t **data, uint32_t *pitch, enum TextureLock lockType);
// R_UnlockTexture: closes it.
bool R_UnlockTexture         (Texture &texture);
// R_CreateTextureWithCopies: a square picture with all its smaller copies, levels of them, for a hand-made relief map.
bool R_CreateTextureWithCopies (uint32_t side, uint32_t levels, Texture &texture);
// R_CreateDxt5TextureWithCopies: a compressed (DXT5) picture with all its smaller copies, for a planet's picture.
bool R_CreateDxt5TextureWithCopies (uint32_t width, uint32_t height, uint32_t levels, Texture &texture);
// R_LockTextureCopy: opens one of a picture's smaller copies for writing.
bool R_LockTextureCopy       (Texture &texture, uint32_t level, uint8_t **data, uint32_t *pitch);
// R_UnlockTextureCopy: closes it.
bool R_UnlockTextureCopy     (Texture &texture, uint32_t level);
// R_CreateTexture: an empty picture of this size and depth, for the usage named.
bool R_CreateTexture         (uint32_t width, uint32_t height, uint32_t bitsPerPixel, enum TextureUsage usageType, Texture &texture);
// R_ReleaseTexture: lets go of a picture's copy on the card.
void R_ReleaseTexture        (Texture &texture);
// R_CreateTextureFromFile: a picture made from a picture file, read only up to a set number of bytes.
bool R_CreateTextureFromFile (const std::string &fileName, Texture &texture);
// R_CreateTallFontTexture: the menus' large font's picture, its letters laid out again in a square picture.
bool R_CreateTallFontTexture       (AVPTEXTURE &tex, enum TextureUsage usageType, Texture &texture);
// R_CreateTextureFromAvPTexture: a picture on the card made from one of the game's own, for the usage named.
bool R_CreateTextureFromAvPTexture (AVPTEXTURE &AvPTexture, enum TextureUsage usageType, Texture &texture);

// vertex buffer functions
bool R_CreateVertexBuffer  (class VertexBuffer &vertexBuffer);
// R_ReleaseVertexBuffer: lets go of a vertex buffer's copy on the card.
bool R_ReleaseVertexBuffer (class VertexBuffer &vertexBuffer);
// R_LockVertexBuffer: opens part of a vertex buffer for writing and gives its place in *data.
bool R_LockVertexBuffer    (class VertexBuffer &vertexBuffer, uint32_t offsetToLock, uint32_t sizeToLock, void **data, enum R_USAGE usage);
// R_UnlockVertexBuffer: closes it, so the card can draw from it.
bool R_UnlockVertexBuffer  (class VertexBuffer &vertexBuffer);
// R_SetVertexBuffer: the vertex buffer the card draws from.
bool R_SetVertexBuffer     (class VertexBuffer &vertexBuffer);
#ifndef USE_D3D9
// Direct3D 9's SetStreamSource(stream, buffer, 0, stride) for the second and third stream (1 and 2) of a vertex declaration: the surface pictures' normals (stream 1) and tangents
// (stream 2). NULL takes the stream off. False for any other stream. Direct3D 9's game code makes the call itself (surface_normals.cpp), so only the other renderers have this.
bool R_SetVertexStream     (uint32_t stream, class VertexBuffer *vertexBuffer);
#endif
// R_DrawPrimitive: this many triangles from the vertex buffer set.
bool R_DrawPrimitive       (uint32_t numPrimitives);
//bool R_DrawIndexedPrimitive(uint32_t numVerts, uint32_t startIndex, uint32_t numPrimitives);
bool R_DrawIndexedPrimitive(uint32_t baseVertexIndex, uint32_t minIndex, uint32_t numVerts, uint32_t startIndex, uint32_t numPrimitives);
uint32_t R_MostTrianglesInOneDraw();   // the most triangles the card draws in one call (its MaxPrimitiveCount); see d3_func.cpp
// A strip of triangles from the game's own memory, with the layout given: triangles + 2 corners, stride bytes apart (Direct3D 9's
// DrawPrimitiveUP with a strip). The tall font's letters and the film's picture are drawn so. False when nothing was drawn. Added 2026-12-15
// for the AvP port, so those two draw with any renderer.
bool R_DrawStripFromMemory(class VertexDeclaration &decl, const void *corners, uint32_t triangles, uint32_t stride);

// index buffer functions
bool R_CreateIndexBuffer   (class IndexBuffer &indexBuffer);
// R_ReleaseIndexBuffer: lets go of an index buffer's copy on the card.
bool R_ReleaseIndexBuffer  (class IndexBuffer &indexBuffer);
// R_LockIndexBuffer: opens part of an index buffer for writing and gives its place in *data.
bool R_LockIndexBuffer     (class IndexBuffer &indexBuffer, uint32_t offsetToLock, uint32_t sizeToLock, uint16_t **data, enum R_USAGE usage);
// R_UnlockIndexBuffer: closes it.
bool R_UnlockIndexBuffer   (class IndexBuffer &indexBuffer);
// R_SetIndexBuffer: the index buffer the card draws from.
bool R_SetIndexBuffer      (class IndexBuffer &indexBuffer);

// vertex declaration
bool R_CreateVertexDeclaration  (class VertexDeclaration *vertexDeclaration);
// R_SetVertexDeclaration: the layout of corners the card reads by.
bool R_SetVertexDeclaration     (class VertexDeclaration &declaration);
// R_ReleaseVertexDeclaration: lets go of a layout's copy on the card.
bool R_ReleaseVertexDeclaration (class VertexDeclaration &declaration);

// vertex shader functions
bool R_CreateVertexShader      (const std::string &fileName, r_VertexShader &vertexShader, VertexDeclaration *vertexDeclaration);
// R_SetVertexShader: the vertex shader the card runs.
bool R_SetVertexShader         (r_VertexShader &vertexShader);
// R_ReleaseVertexShader: lets go of a vertex shader.
void R_ReleaseVertexShader     (r_VertexShader &vertexShader);
// R_SetVertexShaderConstant: numbers into a vertex shader's register, by the register's place in its list.
bool R_SetVertexShaderConstant (r_VertexShader &vertexShader, uint32_t registerIndex, enum SHADER_CONSTANT type, const void *constantData);
// R_UnsetVertexShader: takes the vertex shader off the card.
bool R_UnsetVertexShader();

// pixel shader functions
bool R_CreatePixelShader  (const std::string &fileName, r_PixelShader &pixelShader);

// Where a shader's text comes from (AVP_OpenInteng, its shaders baked in, 2026-11-19). Unset, as the game leaves it: the file shaders/<name>, as always. Set, only by the
// level editor's own code (never by a setting): it gives the text of <name>, a .vsh, a .psh or an .fxh one of them includes, and its length in bytes, or false when it has
// none, which fails that shader as a missing file does. No file is read then; the compile is the same call in its in-memory form, with the same entry, profile and flags.
typedef bool (*R_ShaderTextSource)(const char *name, const char **text, size_t *length);
// R_SetShaderTextSource: sets that source (above); null for none.
void R_SetShaderTextSource(R_ShaderTextSource source);
// Shaders compiled while the game was built (avpx/renderer/shared/shader_built_in.h, added 2026-12-12 for the AvP port). Unset, as the level editor leaves it: every
// shader is compiled from its text, as above. Set only by the game's own start (winmain.cpp), to the list its build made: a shader with that list's
// name and profile whose files are all still the ones it was made from, by SHA-256, takes its code from the list and isn't compiled. Any other is
// compiled from its text, as always, so a shader someone changed still works.
struct BuiltInShader;
// R_SetBuiltInShaders: sets that list (above); null for none.
void R_SetBuiltInShaders(const BuiltInShader *shaders, size_t count);
// R_SetPixelShader: the pixel shader the card runs.
bool R_SetPixelShader     (r_PixelShader &pixelShader);
// R_ReleasePixelShader: lets go of a pixel shader.
void R_ReleasePixelShader (r_PixelShader &pixelShader);
// R_SetPixelShaderConstant: numbers into a pixel shader's register, by the register's place in its list.
bool R_SetPixelShaderConstant (r_PixelShader &pixelShader, uint32_t registerIndex, enum SHADER_CONSTANT type, const void *constantData);
// R_UnsetPixelShader: takes the pixel shader off the card.
bool R_UnsetPixelShader();

// R_NextVideoMode: the options menu's choice goes to the next video mode.
void R_NextVideoMode();
// R_PreviousVideoMode: and to the one before.
void R_PreviousVideoMode();
// R_GetVideoModeDescription: the menu's chosen mode, in words.
std::string& R_GetVideoModeDescription();
// R_SetCurrentVideoMode: makes the menu's chosen mode the one in use.
void R_SetCurrentVideoMode();

// ChangeTranslucencyMode: how what is drawn next mixes with what is there, set only when the game's record says it changes.
void ChangeTranslucencyMode   (enum TRANSLUCENCY_TYPE translucencyRequired);
// ChangeTextureAddressMode: what a stage does past a picture's edge, the same way.
void ChangeTextureAddressMode (uint32_t samplerIndex, enum TEXTURE_ADDRESS_MODE textureAddressMode);
// ChangeFilteringMode: how a stage smooths a picture, the same way.
void ChangeFilteringMode      (uint32_t samplerIndex, enum FILTERING_MODE_ID filteringRequired);
// ChangeZWriteEnable: whether drawing writes depth, the same way.
void ChangeZWriteEnable       (enum ZWRITE_ENABLE zWriteEnable);

// STRAIGHT TO THE CARD (added 2026-12-15 for the AvP port: RenderList.cpp told Direct3D 9 these itself, so it could only be built with it).
// The functions above keep the game's own record of what the card is set to, and leave out a change the record says is made already. These
// don't: they set the card at once and leave the record as it is, because their callers put the card back themselves afterwards
// (RenderList::DrawOpaqueAgain, which draws a list a second time for the light passes and the level editor's tint, and the editor's lines).
void R_StraightSetPicture     (uint32_t stage, texID_t textureID, enum TEXTURE_ADDRESS_MODE addressing);   // a picture on a stage, wrapped or clamped both ways
void R_StraightSetFiltering   (uint32_t stage, enum FILTERING_MODE_ID filtering);                         // read smoothly or not, close up and far away
void R_StraightTakePictureOff (uint32_t stage);                                                            // no picture on a stage
void R_StraightSetTint        (uint32_t colour);   // the colour the level editor's tint pass draws its items in, with its see-through part
void R_StraightTintFilled     (bool filled);       // the tint pass's untextured polygon filled with its tint times its light; false: back to the pass's plain lines
void R_StraightDrawLines      (bool lines);        // polygons drawn as lines, or filled
void R_StraightTintLit        (bool lit);          // OpenGL only (the tint shader's flag alone, the fill left as it is): the tint times the corner's colour, or the tint alone; the editor's outline pass asks it
// THE LEVEL EDITOR'S TINT PASS on a renderer that isn't Direct3D 9 (d3d_render.cpp's DrawTheSelectedInGreen: Direct3D 9 sets these itself with a state block). Begin sets what the pass needs
// (lines: no mixing and the polygons as lines; else the tint mixed by its own alpha and the polygons filled; the depth tested and not written; both sides drawn; a hair nearer than the
// polygon it marks) and notes what was set; End puts the card, and the record of it, back as it was. The renderer that draws nothing does neither.
void R_BeginEditorTintPass    (bool lines, float depthBias = -0.00002f);   // depthBias: Direct3D's DEPTHBIAS, in the depth range 0 to 1 (the Filled polyline outlines ask for their own)
// R_EndEditorTintPass: ends the tint pass (above).
void R_EndEditorTintPass      ();
// THE LEVEL EDITOR'S FLAT DRAWS on a renderer that isn't Direct3D 9 (d3d_render.cpp's DrawEditorTrianglesOf, and the lines beside it: Direct3D 9 keeps its state in a state block). Begin notes the record
// of mixing and of depth writes (the caller changes them run by run through ChangeTranslucencyMode and ChangeZWriteEnable) and sets Direct3D's depth bias (its DEPTHBIAS, in the depth range 0 to 1,
// negative: nearer) as a polygon offset; End puts the record and the card back. The depth test, both sides drawn and the fill are left as the card has them, as Direct3D's pass leaves them.
void R_BeginEditorFlatPass    (float depthBias);
// R_EndEditorFlatPass: ends the flat draws (above).
void R_EndEditorFlatPass      ();
// THE LEVEL EDITOR'S THREE ORTHOGRAPHIC VIEWS (point and track editing: DrawEditorOrthoViews) on a renderer that isn't Direct3D 9, which keeps its state in a state block. Begin notes the card (the
// viewport, the depth test, the culling, the scissor, the mixing and the depth writes) and sets what the views need: the viewport is the box of the window the 640 by 480 screen is laid over (x, y from the
// window's top left, in pixels), no depth test or depth writes, no mixing, both sides drawn, the scissor test on. Scissor cuts the drawing to a box of the window (the same measures); End puts the card back.
void R_BeginEditorOrthoPass   (int boxLeft, int boxTop, int boxWidth, int boxHeight);
// R_EditorOrthoScissor: cuts the views' drawing to a box of the window (above).
void R_EditorOrthoScissor     (int x, int y, int width, int height);
// R_EndEditorOrthoPass: ends the views (above).
void R_EndEditorOrthoPass     ();
// A list of triangles from the game's own memory, with the layout given: count corners (a whole number of triangles), stride bytes apart (Direct3D 9's DrawPrimitiveUP with a list), drawn with the
// effect that is set. False when nothing was drawn. The level editor's flat triangles are drawn so on OpenGL; the renderer that draws nothing draws none.
bool R_DrawListFromMemory     (class VertexDeclaration &decl, const void *corners, uint32_t count, uint32_t stride);
// THE EDITOR'S TRIANGLE GROUPS' OCCLUSION QUERIES on a renderer that isn't Direct3D 9 (R_EditorTriangleGroupPixels says what they answer): Collect gives each answer that has come back from the frame
// before to the callback (group, pixels that passed the depth test) and lets those queries go; Begin and End round the draw of one group's triangles make the query for the next frame's Collect.
void R_EditorGroupPixelsCollect(void (*answer)(int group, int pixels));
// R_EditorGroupPixelsBegin: starts one group's query (above).
void R_EditorGroupPixelsBegin (int group);
// R_EditorGroupPixelsEnd: ends it.
void R_EditorGroupPixelsEnd   ();

// The same for lines (the level editor's world lines, Direct3D 9's D3DPT_LINELIST): count corners, a whole number of lines (two each), stride bytes apart, drawn with the effect that is set, one
// pixel wide: OpenGL 3.3 core has no wide line, and the editor draws its thick ones as five thin copies. False when nothing was drawn; the renderer that draws nothing answers false.
bool R_DrawLinesFromMemory    (class VertexDeclaration &decl, const void *corners, uint32_t count, uint32_t stride);
// The level editor's view in a BOX of its window (R_SetEditorMainViewport; its split screen and the Sky Map's ground inset), on a card whose viewport is the renderer's to set: Direct3D 9 sets and puts
// back its own viewport object and does not call these. Box makes the card's viewport the box (x, y from the window's top left, in pixels) for the world's drawings, Whole puts the whole window back.
// ClearBox clears a box of the window to a colour (0xAARRGGBB), and its depth as well when asked, whatever was drawn there; the box is cut to the window.
void R_StraightBoxViewport    (int x, int y, int width, int height);
// R_StraightWholeViewport: the card's viewport back to the whole window (above).
void R_StraightWholeViewport  ();
// R_StraightClearBox: clears a box of the window (above).
void R_StraightClearBox       (int x, int y, int width, int height, unsigned int colour, bool depthToo);
// The level editor's Untextured (R_SetEditorUntextured): a picture of 1 by 1 pixel of that colour on stage 0, made again when the colour
// changes. False when the card won't make it; then nothing is set.
bool R_SetPlainPicture        (uint32_t colour);

// R_ClearZBuffer: clears the depth buffer.
void R_ClearZBuffer();

// InitialiseDirect3D: starts the renderer (its name is the original's, whichever renderer it is); false when the game can't draw.
bool InitialiseDirect3D();
// R_ChangeResolution: the screen made a new size, with what lives on the card made again.
bool R_ChangeResolution		(uint32_t width, uint32_t height);
// DrawAlphaMenuQuad: a menu picture at a place on the screen, as see-through as alpha says.
void DrawAlphaMenuQuad		(uint32_t topX, uint32_t topY, texID_t textureID, uint32_t alpha);
// DrawTallFontCharacter: one letter of the menus' large font, from its place on the font's picture.
void DrawTallFontCharacter	(uint32_t topX, uint32_t topY, texID_t textureID, uint32_t texU, uint32_t texV, uint32_t charWidth, uint32_t charHeight, uint32_t alpha);
// DrawCloudTable: declared only: nothing defines or calls it.
void DrawCloudTable			(uint32_t topX, uint32_t topY, uint32_t wordLength, uint32_t alpha);
// DrawFadeQuad: black over the screen, as dark as alpha says (alpha / 256, at most 255).
void DrawFadeQuad			(uint32_t topX, uint32_t topY, uint32_t alpha);
// DrawSmallMenuCharacter: one letter of the menus' small font, in a colour.
void DrawSmallMenuCharacter (uint32_t topX, uint32_t topY, uint32_t texU, uint32_t texV, uint32_t red, uint32_t green, uint32_t blue, uint32_t alpha);
// DrawQuad: a picture on the screen in a box, in a colour, mixed as asked, smoothed.
void DrawQuad				(uint32_t x, uint32_t y, uint32_t width, uint32_t height, texID_t textureID, uint32_t colour, enum TRANSLUCENCY_TYPE translucencyType);
// DrawQuad with no filtering: every texel of the texture lands on one pixel when the quad is the texture's size. The game never calls it; the editor draws inteng's
// own menu font with it, one letter a texture (white where a bit is set, see-through elsewhere), in the letter's colour. (Added 2026-11-16 for the AvP port.)
void DrawQuadSharp			(uint32_t x, uint32_t y, uint32_t width, uint32_t height, texID_t textureID, uint32_t colour, enum TRANSLUCENCY_TYPE translucencyType);
// DrawFmvFrame: a film's frame, from its pictures (fmvPixel.psh makes the colour).
void DrawFmvFrame			(uint32_t frameWidth, uint32_t frameHeight, const std::vector<texID_t> &textureIDs);
// DrawFontQuad: one letter of a font, from its place on the font's picture, in a colour.
void DrawFontQuad			(uint32_t x, uint32_t y, uint32_t charWidth, uint32_t charHeight, texID_t textureID, float *uvArray, uint32_t colour, enum TRANSLUCENCY_TYPE translucencyType);

// A screen of text and menu pictures drawn into another swap chain, between the game's own frames: the chain's back buffer cleared to
// background (an ARGB colour), then everything fill(context) draws with Font_DrawText and the other screen-list calls, at width by height
// pixels, then the chain presented. The game never calls it; AVP_OpenInteng's panels do (R-DRAW-CHAIN-1, d3d_render.cpp says the rules).
// Gives back true when the chain was presented. Added 2026-11-14 for the AvP port.
struct IDirect3DSwapChain9;
// R_DrawScreenToChain: draws that screen and presents the chain (above).
bool R_DrawScreenToChain	(IDirect3DSwapChain9 *chain, uint32_t width, uint32_t height, uint32_t background, void (*fill)(void *context), void *context);
// While the level editor adds its panels to the game's own frame (after the level, before the frame is shown), its text and menu calls ask for
// places in pixels, as they are while a level runs, and not on the menus' 640 by 480 grid, which is what they read outside a running level.
// Off again when it's done. R_DrawScreenToChain sets the same switch for its own list. Added 2026-11-15 for the AvP port
// (R-DRAW-CHAIN-1 D4).
void R_SetScreenPlacesInPixels	(bool inPixels);
// The object the level editor has selected, as the game's display block, or 0 for none: it is drawn again in green over the level, a pass of
// its own (a see-through green over the solid modes, green lines in the wire modes), and nothing else changes. Only the editor sets it. Added
// 2026-11-15 for the AvP port (R-DRAW-CHAIN-1 D5).
// The level editor's switch for the draw mode's fill: each drawing of the world lists sets the card's fill (lines or solid) from WireFrameMode itself, and
// the screen lists after it are solid. Without it the last drawing of a frame took the fill the HUD's adds had left, so the nearest polygons were solid
// in a wire mode. Only the editor sets it; the game never does. (d3d_render.cpp)
void R_SetEditorFillFollowsWire	(bool on);

// THE LEVEL EDITOR'S THREE ORTHOGRAPHIC VIEWS (inteng's track and point screens: top left the x/y view, top right the z/y view, bottom left the x/z view;
// bottom right is left to the 3D view). A drawing of its own over the level, in inteng's 640 by 480 screen laid over the box of the window the editor gives:
// every polygon edge of every module and object in play, as lines, with a black ground behind each quarter, a crosshair at the 3D cursor, and the
// selected objects in green. Only the editor turns it on; the game never does. Added 2026-11-15 for the AvP port.
// A view's numbers are inteng's own view record (FUN_004f3e30): a place on the 640 by 480 screen (origin), world units a pixel stands for (scale), and the
// world place that origin shows (world); a world place maps to the screen as (world - worldOffset) / scale + origin, x across for the x/y and x/z views, z
// across and FLIPPED for the z/y view, y down, and z down FLIPPED for the x/z view.
struct EditorOrthoView
{
	int originX, originY;
	int scaleX, scaleY;
	int worldX, worldY, worldZ;
};
// EditorOrtho: the three views' settings: on, the level's polygons too, each view's numbers, the box of the window, and the crosshairs.
struct EditorOrtho
{
	bool on;
	bool showLevel;                      // true: the level's own polygons are drawn in the views too (a stand-in; inteng's screen shows only the track)
	EditorOrthoView views[3];            // 0: x across, y down; 1: z across (flipped), y down; 2: x across, z down (flipped)
	int boxLeft, boxTop, boxWidth, boxHeight;   // the window's pixels the 640 by 480 screen is laid over
	bool crossShown[3];                  // a crosshair in each view, at the screen place given (FUN_00553ab0's own drawing is not read: a small cross, ours)
	int crossX[3], crossY[3];
};
// R_SetEditorOrtho: the three views' settings (above).
void R_SetEditorOrtho			(const EditorOrtho *settings);
// Lines drawn in the three views in the world places given (the track's own space on the track screens), each in its own ARGB colour: up to 4096; count 0 none
struct EditorOrthoLine
{
	int x0, y0, z0, x1, y1, z1;
	unsigned int colour;
};
// R_SetEditorOrthoLines: the lines drawn in the three views (above).
void R_SetEditorOrthoLines		(const EditorOrthoLine *lines, int count);
// The most lines R_SetEditorWorldLines takes; more are left out. The waypoint display draws every AI module's boxes and links at once (genshd1 v2d: about 235,000 lines);
// the editor's side (level_view.cpp) keeps to the same number. It was 4096. (2026-11-19, for the waypoint display.)
static const int kEditorWorldLinesMost = 524288;
// Lines drawn in the level editor's 3D view, in the level's own world places (millimetres, the places the view's objects have), each in its own ARGB colour: up to kEditorWorldLinesMost; count 0 none. They are
// drawn in the last drawing of a frame, after the whole level is in the depth buffer, so a wall hides a line behind it, about three pixels wide, and everything the drawing changes on the card is
// put back. EDITOR ONLY: the game never calls this, and with no lines set no game draw path does anything different. Added 2026-11-15 for the AvP port (the waypoint boxes and the
// entry-point markers of the level editor's Waypoint mode).
struct EditorWorldLine
{
	int x0, y0, z0, x1, y1, z1;
	unsigned int colour;
};
// R_SetEditorWorldLines: the lines drawn in the editor's 3D view (above).
void R_SetEditorWorldLines		(const EditorWorldLine *lines, int count);
// Flat filled triangles drawn in the level editor's 3D view, in the level's own world places (millimetres), each in its own ARGB colour (the alpha is ignored: opaque): up to 4096; count 0 none. Drawn
// in the same last drawing of a frame as the lines (R_SetEditorWorldLines), a little before them, compared with the level's depth (a wall hides one behind it) and not written into it, with the same
// small pull toward the camera so a triangle lying in a wall's own plane shows over it. EDITOR ONLY: the game never calls this, and with no triangles set no game draw path does anything different.
// Added 2026-11-16 for the AvP port (the level editor's light markers and Stability faces, which inteng draws as filled flat polygons).
// A SOLID MODEL'S triangles (Modified 2026-12-14 for the AvP port: the level editor's ships on Sky Map drew their far side over their near one): with this
// group they write their depth, so the model hides itself. Any other group is drawn against the depth, writing none
int const kEditorSolidGroup = -2;
// A SEE-THROUGH MODEL'S triangles (added 2026-12-14 for the AvP port: the level editor's ship hull, lining its rooms up, "transparent"): with
// this group they are blended by their own alpha (the colour's top byte: 0 none of it, 255 all of it) over what is behind them, against the
// depth and writing none. The caller sorts them far to near, so the nearer ones are laid over the farther
int const kEditorSeeThroughGroup = -3;

// EditorWorldTriangle: one flat triangle in the editor's 3D view: its corners, its colour, its group, and its picture with the corners'
// places on it.
struct EditorWorldTriangle
{
	int x0, y0, z0, x1, y1, z1, x2, y2, z2;
	unsigned int colour;
	int group = -1;   // -1: none (the default, so a builder that forgets it never makes a group). A group of triangles that follow one another with the same number (0 or more) is drawn inside an occlusion query (R_EditorTriangleGroupPixels says how many of its pixels were seen)
	// A PICTURE ON IT (added 2026-12-14 for the AvP port: a ship on Sky Map was one colour to a triangle, with no picture on it): -1 for none, the
	// triangle in its one colour (the default, so every builder before this one draws as it did), or the number of a picture given by R_SetEditorPicture, laid on the
	// triangle by its corners' places on it (u across, v down: 0 to 1 over the picture, repeated past its edges), each pixel the picture's colour times the triangle's
	int picture = -1;
	float u0 = 0.0f, v0 = 0.0f, u1 = 0.0f, v1 = 0.0f, u2 = 0.0f, v2 = 0.0f;
};
// R_SetEditorWorldTriangles: the triangles drawn in the editor's 3D view (above).
void R_SetEditorWorldTriangles	(const EditorWorldTriangle *triangles, int count);
// The level editor's lit and textured views (added 2026-12-14 for the AvP port: "I want to be able to see the sky outside from inside the ship's
// rif in other modes"): on, the sky is drawn behind the level from any room, sky module or not, and where there is no star system on, Sky Map's
// globe of stars in the starfield's place. Only the editor sets it; off, the game draws its sky as it always has
void R_SetEditorSkyBehind(bool on);
// THE EDITOR'S PICTURES for its triangles (EditorWorldTriangle picture; added 2026-12-14 for the AvP port). Picture number 0 to kEditorMostPictures - 1: width by height
// ARGB pixels, the top row first, each side 1 to kEditorPictureMostSide. A copy is kept here and sent to the card only when it changes, so it can be given every frame.
// No pixels (null, or a side of 0 or less) takes the picture away. false, and nothing changed, for a number or a size out of range. EDITOR ONLY: the game never calls it
int const kEditorMostPictures = 64;
int const kEditorPictureMostSide = 2048;   // the most pixels a side of an editor picture may have
// R_SetEditorPicture: gives the picture of that number (above).
bool R_SetEditorPicture		(int number, const unsigned int *argb, int width, int height);
// An editor picture (the numbers R_SetEditorPicture was given, with the version that call's count of changes has reached) laid on stage 0 for a renderer that isn't Direct3D 9: the card's copy is made the
// first time it is asked for and again when the version moves, its sides stretched to the card's powers of two when they are not, read smoothly and repeated past its edges, as Direct3D 9's draw of a run with
// a picture has it. The next picture the game sets on stage 0 takes it off. False, and nothing set, when the card makes none (the triangles are then drawn in their own colour); the renderer that draws nothing answers false.
bool R_SetEditorPictureOnStage	(int number, unsigned int version, const unsigned int *argb, int width, int height);
// How many pixels of the triangle group with this number were drawn (passed the depth test) in the last frame whose answer has come back: 0 is "hidden" (by the level, or off the screen), -1 is "not known (yet)".
// One frame late. Editor only: the game never sets a group, so it never asks.
int R_EditorTriangleGroupPixels(int group);
// The level editor's 3D view in a box of the window, not the whole of it (the bottom right quarter of the three-view layout): the world's drawings go into
// that box of the window (x, y, width, height in pixels), with the projection's aspect made the box's own; the screen lists (HUD, panels) still go over the whole
// window. Off (on false) puts the game's own projection back. Only the editor sets it. Added 2026-11-15 for the AvP port.
// A box under 16 by 12, or starting left of or above the window (x or y under 0), is taken as off: the per-pixel lights divide by the box's width plus
// twice its left (pixel_lights.cpp SetScreenConstant). (Modified 2026-12-11 for the AvP port.)
void R_SetEditorMainViewport	(bool on, int x, int y, int width, int height);
// Editor-only: draws everything waiting in the lists NOW, into the box set by R_SetEditorMainViewport, and starts them again (the frame stays open). The editor's split screen draws each extra
// camera's world this way inside one frame, then the main view as usual. Does nothing when no frame is open.
void R_EditorFlushWorld			(void);
// THE LIVE PLOT'S VIEWS, editor only (2026-11-21: the modules update on the map as they are built, and the little picture shows progress as
// volumes are placed on it). The editor's lines are kept in two slots: 0 is R_SetEditorWorldLines' own list (R_SetEditorWorldLines(l, n) is
// R_SetEditorWorldLinesSlot(0, l, n)), 1 a second list for a view drawn after the main view. Each slot keeps its own copy on the card, sent again only when its lines
// change. A slot outside 0..1 is refused. With none of these called, every drawing is as before: the frame's last drawing draws slot 0, an early drawing draws none.
void R_SetEditorWorldLinesSlot	(int slot, const EditorWorldLine *lines, int count);
// As R_EditorFlushWorld (everything waiting drawn now, into the box set by R_SetEditorMainViewport, with the view drawn last), and with this slot's lines, so the main view
// keeps its lines when another view is drawn after it in the same frame. Does nothing when no frame is open.
void R_EditorFlushWorldWithLines	(int slot);
// Which slot the frame's last drawing draws: 0 at the start (as before), 1, or -1 for none. Anything else changes nothing.
void R_SetEditorFinalLinesSlot	(int slot);
// Clears this box of the window now (x, y, width, height in pixels), colour (ARGB) AND depth, so a view drawn after the main view isn't hidden by the main view's walls.
// Only in an open frame, only inside the window. For the live plot: the main view flushed with its lines, then this box cleared, then the inset drawn into it.
void R_EditorClearBox			(int x, int y, int width, int height, unsigned int colour);
// Added 2026-12-08 for the AvP port (the level editor's ground inset): R_EditorClearBox also empties the surface pictures, whole, when they already hold the main
// view's walls, so a view drawn there finds no surface of the main view's. And the world's triangles in two slots, as the lines: slot 0 is R_SetEditorWorldTriangles'
// own, drawn with the drawing that draws slot 0's lines; slot 1 is for a view drawn after the main view, drawn with that view (R_SetEditorFinalLinesSlot(1)).
void R_SetEditorWorldTrianglesSlot	(int slot, const EditorWorldTriangle *triangles, int count);
// Added 2026-12-08 for the AvP port, for the level editor's ground inset: while a view drawn after the main one (R_EditorClearBox before it) is drawn into its box, that box (x, y, width, height in pixels):
// the per-pixel lights turn its pixels into rays by it (pixel_lights.cpp SetScreenConstant). false otherwise
bool R_EditorLaterViewBox		(int box[4]);
// Added 2026-12-08 for the AvP port: how many frames the sun's label (sun_light.h SunLight_Label, DrawTheSunsLabel) has been drawn in since the start, for a tool
// that must never show it; held at a billion
int R_SunLabelFramesDrawn		();
// The level editor's Untextured: every polygon of the level is drawn with one plain texel of the colour given (ARGB), so it is as the level's light makes it,
// whatever the draw mode. Off (false) draws the textures as the game does. Only the editor sets it. Added 2026-11-15 for the AvP port.
void R_SetEditorUntextured		(bool on, unsigned int colour);
// The level editor's No Textures (inteng's Strategy Data entered with load flag 0x80: FUN_00522ab0 -> FUN_0046e700(0x93)): while the card draws lines, the level's UNTEXTURED polygons (the
// game's items with no texture of their own; inteng leaves its kinds 2 / 3 as they are) are drawn FILLED, as the level's light makes them, and every other polygon of the level is drawn
// again as a line in lineColour (ARGB), unlit, over its lit line (inteng makes each textured polygon a line, kind 0xe, with flag 2: its colour as it is). An untextured polygon of a block
// the editor tints is filled in its tint, in the light (inteng paints the block's shape that colour). Off (false): as the game draws. Only the editor sets it. Added 2026-11-17
// for the AvP port.
void R_SetEditorFillUntextured	(bool on, unsigned int lineColour);
// The level editor's Use Polygon View Distance (inteng's Construction > Options 0x1f6, DAT_00636f84: FUN_00474ee0, every frame, gives the view the hazing bit 0x100
// and makes its haze start and end, VDB_H1 / VDB_H2, the view distance, so the polygons past it are cut there one by one, not each object as a whole): the camera's
// farthest is this many millimetres, in place of the game's 1000 metres. 0, or anything not between the camera's nearest and the game's farthest, gives the game's
// own back. Only the editor sets it. Added 2026-11-18 for the AvP port.
void R_SetEditorFarPlane		(float millimetres);
// The level editor's Prefer .BMP over .RIM (inteng's Construction > Options 0x1f5, DAT_00636f88, read by its picture loader FUN_0046df30): while on, a level's
// pictures loaded from then on are tried first as "<name>.bmp" (the ending after the name's last '.' made .bmp) and read by bmp_picture.h, opaque; the .RIM
// when there's none. Only the editor sets it. Added 2026-11-18 for the AvP port.
void R_SetEditorPreferBmp		(bool on);
// The level editor's MISSING PICTURES (Added 2026-11-17 for the AvP port: a map someone gives you very likely lacks some of its pictures):
// the level loader makes a textured polygon whose picture can't be had (no file, a refused name, no list of pictures at all) a white unlit line, I_Polyline, which the game leaves out.
// R_SetEditorDrawPolylines(true) draws those polygons as lines, as inteng does (its kind 0xe). R_SetEditorCountMissingPictures(true) says each picture that couldn't be loaded in the
// log, once however many lists name it, and counts them; R_EditorMissingPictures gives the count for the last level loaded, the polygons made lines, whether it had no list of
// pictures at all, and how many names were past the 4096 one file may ask for (not loaded, not named: the log says once that there are too many).
// Only the editor sets them: the game draws and logs as it always did.
void R_SetEditorDrawPolylines	(bool on);
// The level editor's PLAIN POLYGONS PAINTED WHITE (added 2026-12-09 for the AvP port). A plain polygon has no texture (the file's kinds 2 / 3); the editor draws it in
// its own colour word, read as 0xRRGGBB (kshape.cpp). Inteng's screens that load no textures (the hub, Module Linking, Adjacent Modules, Path, Waypoint) and Strategy
// Data's No Textures paint every level shape white (FUN_0046da70), plain polygons too. R_SetEditorPlainWhite(true) draws the level's plain polygons white there, times
// the light as before. Without it, 0x7fff, the colour word Rebellion's own files give them, shows BLUE (0, 127, 255) on those screens. The editor's tints are drawn
// in a pass of their own and keep their colours: Waypoint's GREEN module (one whose MODULEDT holds a WAYPOINT chunk: R-11, FUN_00588e60) is one of them, drawn
// over the white by the editor's tint (its waypoint_mode.h, UpdateModuleTints), so white plain polygons there are right.
// False: each in its own colour, as before. Only the editor sets it; the game never draws a plain polygon that way.
void R_SetEditorPlainWhite	(bool on);
// R_SetEditorCountMissingPictures: whether the drawing counts the pictures it can't find (R_EditorMissingPictures says how many).
void R_SetEditorCountMissingPictures	(bool on);
// R_EditorMissingPictures: the counts of the last drawing: pictures missing, polygons with none, and whether there was no list.
void R_EditorMissingPictures	(int *picturesMissing, int *polygonsWithoutPicture, bool *noPictureList, int *picturesPastLimit);
// The extent in the world of everything the three views draw, from the polygons of the display blocks in play: false when there is none yet
bool R_EditorOrthoBounds		(int mins[3], int maxs[3]);
struct displayblock;
// The editor's tinted blocks (R_SetEditorTintedBlocks, below), a colour for each (ARGB; null colours: green): the editor's link colours of Module Linking, a module drawn in one, its linked modules in another
void R_SetEditorMixed				(bool on);   // the editor's tinted blocks are drawn SOLID even in a wire draw mode (inteng's Mixed: wire modules, painted linked ones; editor only)
// The level editor's water (d3d_render.cpp, 2026-12-01): shown or hidden, every AvPx water surface and waterfall; flat, a water surface's corners at its
// height and no ripple made by the map, its picture still moving. Editor only: the game never calls it (shown, not flat)
void R_SetEditorWater			(bool shown, bool flat);
// This frame's AvPx water tiles and waterfall sheets, as the draws counted them (0 and 0 when the water is hidden): for the editor's state line
void R_EditorWaterDrawn			(int *tiles, int *sheets);
// The level editor's water WIRE (d3d_render.cpp; added 2026-12-05 for the AvP port): the water's own squares drawn again as lines over it, moving with its corners.
// surface: kEditorWaterWireNone for none, kEditorWaterWireEvery for every surface, else that AvPx surface's index (AvPxWaterSurfaces). While any is asked
// for, the editor's flat look is off (the corners move with the waves too). Editor only: the game never calls it (no wire)
enum { kEditorWaterWireNone = -2, kEditorWaterWireEvery = -1 };
// R_SetEditorWaterWire: which water surface is drawn as lines: one, every one, or none (above).
void R_SetEditorWaterWire		(int surface);
// This frame's wire, as its draws counted it: the tiles, the draws (a tile, or its quarters), and the squares drawn as lines (two triangles each)
void R_EditorWaterWireDrawn		(int *tiles, int *draws, int *squares);
// The level editor's AvPx water surfaces and waterfalls, once a frame after its main view's world (d3d_render.cpp): the game does it in its HUD pass, which the
// editor doesn't run. draw false: none this frame. Editor only: the game never calls it
void R_EditorWaterFrame			(bool draw);
// The level editor's GLASS (the level's see-through polygons), after each of its views' worlds (d3d_render.cpp): the game draws them in its HUD pass,
// which the editor doesn't run. Editor only: the game never calls it
void R_EditorSeeThroughFrame		(void);
// THE LEVEL EDITOR'S SKY MAP AS A LITTLE MODEL OF THE STAR SYSTEM (avpx/renderer/shared/editor_sky_map.h; added 2026-12-08 for the AvP port). EDITOR ONLY: the
// game never calls these, and with nothing set no game drawing changes.
// ITS BALLS: each body of the system as a ball with its own look, as the sky draws a body (avpx/shaders/hlsl/skyBodyLook.fxh): a star glowing in its
// colour, a planet or a moon lit on the side that faces the star that lights it, a gas giant with its bands. Drawn in the main view's
// drawing (the one that draws slot 0's lines), after the world and before the editor's triangles and lines, farthest first, each disc
// with the depth of its round face, so the editor's lines pass behind and in front of it. Up to kEditorBallsMost (more are left out);
// count 0 none. A ball with a radius under 1, or a number that isn't one, is left out whole.
static const int kEditorBallsMost = 64;
// Its look: each kind is drawn by its own shader (editor_sky_map.cpp says which); a pulsar's and a black hole's are their own
enum { kEditorBallStar = 0, kEditorBallPlanet = 1, kEditorBallGiant = 2, kEditorBallPulsar = 3, kEditorBallHole = 4, kEditorBallLooks = 5 };
// EditorBall: one body of a star system as the editor's Sky Map draws it: where, how big, its look and what lights it (each part says).
struct EditorBall
{
	int x, y, z;                // its middle, in the level's own world places (millimetres)
	int radius;                 // in millimetres, 1 or more
	int look;                   // kEditorBallStar, kEditorBallPlanet (a planet or a moon), kEditorBallGiant (a gas giant: its bands), kEditorBallPulsar or kEditorBallHole
	unsigned int colour;        // its colour (ARGB, the alpha unused): a planet's or a moon's already times the colour of the star that lights it
	float toLamp[3];            // a planet's or a moon's: the way from it to the star that lights it, in the world (any length); 0s: lit all round
	float darkSide;             // how much light its dark side keeps, 0 to 1
	float axis[3];              // the way its spin axis points, in the world (any length); 0s for none
	float reach = 0.0f;         // how far its drawing reaches from its middle, in its radii (a star's glow, a pulsar's beams, a black hole's gas); under 1: its look's own
	float extra[4] = {};        // its kind's own four numbers, given to its kind's shader as c11 (a pulsar's or a black hole's: their shaders say what each is;
	                            // a planet's or a moon's: its air's clear sky's colour 0 to 1, and .w 1 for an air, editorBall.psh)
	// ITS AIR SEEN FROM SPACE (added 2026-12-14 for the AvP port; editorBall.psh, skyBodyLook.fxh THE AIR SEEN FROM SPACE): what one
	// thickness of its air takes of red, green and blue, and what its haze lets through (the game's own air's lossInOneAir and raysKept,
	// sun_light.h); its clouds' colour, 0 to 1; and which of R_SetEditorBallWrap's pictures holds its clouds, -1 for none. A planet or a moon
	// with an air only (extra[3] 1)
	float airLoss[4] = {};
	float cloudColour[3] = {};
	int cloud = -1;
	// ITS WIND AND ITS HAZE (added 2026-12-14; editorBall.psh AirMore): how far its clouds have gone round it east, 0 to under 1 of a
	// round, and how bright its haze's slightest halo is, 0 to 1, 0 for none. A planet or a moon with an air only
	float cloudTurn = 0.0f;
	float haze = 0.0f;
	// ITS HALO (added 2026-12-14; editorBall.psh HaloLook): its colour, 0 to 1, and how far it reaches in its radii (sun_light.h
	// SunSums::HaloLookOf: the air's own fog scaled down to its ball). A planet or a moon with an air only
	float haloLook[4] = {};
	// which body of the star system it is, from 0, -1 for none (added 2026-12-14: the sky's pass asks for its pictures by it, R_EditorSkyBodyWears)
	int body = -1;
	// ITS PICTURE WRAPPED ROUND IT (added 2026-12-12 for the AvP port: Sky Map's planets and moons wearing a picture each): which of
	// R_SetEditorBallWrap's pictures, -1 for none (drawn by its colour, as before); and two ways in the world, square to its axis and to each
	// other, one long: where its picture's middle column (longitude 0) faces now, which turns with its spin, and a quarter turn east of that.
	// A planet or a moon only, drawn by editorBall.psh
	int wrap = -1;
	float wrapMiddle[3] = {};
	float wrapEast[3] = {};
};
// R_SetEditorBalls: the Sky Map's balls (editor_sky_map.cpp checks each).
void R_SetEditorBalls			(const EditorBall *balls, int count);
// A PICTURE TO WRAP ROUND A BALL (added 2026-12-12 for the AvP port): number 0 to kEditorBallWrapsMost - 1; since 2026-12-14 a
// whole planet picture file, `bytes` long, as the game reads one (planet_picture_file.h: DXT5, twice as wide as high, a power of 2 from 4 to
// 2048 across, with all its smaller copies; the north pole along the top, the left edge at longitude -180 degrees). Anything else is refused
// (false) and that number has no picture. file null lets that number's picture go (true). The editor checks the file before it gets here,
// with the game's own PlanetPicture_Check; it is checked again here. 64 (16 before 2026-12-14): the editor reads a picture when a ball first
// wears it, so only the pictures worn are held, each 174,928 bytes at 512x256
static const int kEditorBallWrapsMost = 64;
// R_SetEditorBallWrap: a planet picture's file for the Sky Map, by its number (above).
bool R_SetEditorBallWrap		(int number, const unsigned char *file, size_t bytes);
// ITS STAR GLOBE: the stars and the gas clouds round the system, on a sphere round the eye seen from inside (star_globe.h, which nothing of
// the editor's is in); seed (the editor makes it from the system's name) gives each system its own sky, the same every frame. Drawn first in
// the main view's drawing, over whatever was there, the sky's colour too, with no depth. on false: none
void R_SetEditorStarGlobe		(bool on, unsigned int seed);
// Whether the balls' shader could be made on this card (it is tried here the first time): false, and the editor draws its plain solids
bool R_EditorSkyMapDrawable		(void);
void R_SetEditorDrawObjectsOutsideModules	(bool on);   // objects that no module holds are drawn after the modules (a file of models has no module: the game draws an object with the module that holds it and leaves the rest out) (editor only; the game never calls it)
void R_SetEditorHiddenBlocks		(const struct displayblock *const *blocks, int count, bool everyPlacedObject, bool everyModule);   // these blocks (and, when asked, every placed object, every module) are not drawn at all (editor only)
void R_SetEditorHighlightedPolygons	(const struct displayblock *const *blocks, const int *items, int count, unsigned int argb);   // polygon items[i] of blocks[i], each drawn in argb over the level (editor only)
void R_SetEditorTintedBlocks	(const struct displayblock *const *blocks, const unsigned int *colours, int count);   // up to 256 objects, each in its colour (all green with no colours)
// The level editor's marks (the tinted blocks above) under AvPx's lighting, its lit looks on Strategy Data > Normal (editor_kept_marks.h). 0: each drawing of the list draws
// its marks before the frame's lights and sun, as it always has. 1: the marks are kept to the end of the frame and drawn after the lights and the sun, half over the lit
// block. 2: the same, and each marked block is first drawn again as the unlit view draws it, so it looks as it does with the lighting off. Any other number is 0.
// Editor only: the game never calls it, so the game's frame is drawn exactly as before. Added 2026-12-06 for the AvP port
void R_SetEditorTintLook		(int look);
void R_SetEditorSelectedSection	(const struct section_data *section);   // this hierarchy section (of the model the editor shows) is drawn again in yellow (editor only; null: none)
void R_SetEditorTurret	(struct section_data *turret, int type, int sub, int timer, int elevation);   // inteng's turret sequence in the Hierarchy view: the sections under `turret` play sequence type.sub at `timer`, `turret` itself is turned by `elevation` degrees (editor only; turret null: none)
int R_EditorSelectedItemsDrawn	();   // how many list items the last green pass drew, for the editor's report
// CreateScreenShotImage: saves a picture of the screen.
void CreateScreenShotImage  ();
// DeRedTexture: takes pure red out of a picture (the small font's red grid, which would bleed into its letters).
void DeRedTexture           (Texture &texture);
// SetTransforms: works out the matrices every renderer draws with, from the screen's size and the field of view (render_start.cpp).
void SetTransforms();
// R_GetNumVideoModes: how many video modes the card offers.
uint32_t R_GetNumVideoModes();
// R_GetDeviceName: the name of the card in use.
char*    R_GetDeviceName();

// WHAT THE RENDERER BEING BUILT CALLS ITS THINGS. The game holds the pictures, buffers and shaders a renderer makes, and hands them back to
// it, but never looks inside. So it needs only their names, which each renderer gives in a small file of its own, with no graphics or
// system headers in it. A file that does look inside (it talks to Direct3D 9 itself) includes d3_func.h. (Modified 2026-12-15 for the AvP
// port: this took in all of d3_func.h, so every includer took in Direct3D 9 too.)
#ifdef USE_D3D9
	#include <d3d9_handles.h>
#endif

// The renderer that draws nothing, for the headless game on any system (Added 2026-12-15 for the AvP port)
#ifdef USE_NULL_RENDERER
	#include "render_null_handles.h"
#endif

#ifdef USE_OPENGL
	#include "ogl_func.h" // doesn't exist yet
#endif

#ifdef USE_GLIDE
	#include "glide_func.h" // hehe
#endif

#endif // include guard