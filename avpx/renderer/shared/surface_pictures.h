// One drawing of the surfaces each frame, for every light to read. Written 2026-11-04 for the AvP port.
// Modified 2026-11-06 for the AvP port:
//   says whether the last drawing used the fixed buffer, for the NORMAL LINES view
// Modified 2026-12-06 for the AvP port:
//   SurfacePictures_Draw can add to what the pictures hold (addToWhatIsThere), for a frame whose lists were drawn early
// See surface_pictures.cpp for how it works.

#ifndef SURFACE_PICTURES_H
#define SURFACE_PICTURES_H

#ifdef USE_D3D9
#include <d3d9.h>
#else
// No Direct3D here: the card's device is named so that the declarations below read, and nothing more (modified 2026-12-15 for the AvP port)
struct IDirect3DDevice9;
// A pointer to the Direct3D 9 device; here it is only named so the declarations below read
typedef struct IDirect3DDevice9 *LPDIRECT3DDEVICE9;
struct IDirect3DSurface9;
struct IDirect3DTexture9;
#endif

// Whether this card has what the pictures need at all: shader model 3, and three pictures drawn at once. Without that, nothing that
// feeds the pictures needs to run.
bool SurfacePictures_CardCanDrawThem(LPDIRECT3DDEVICE9 device);

// Whether the pictures exist, making them the first time it's asked. False on a card that can't do this, and then no light may rely on them.
bool SurfacePictures_Ready(LPDIRECT3DDEVICE9 device);

// Whether what draws the relief pictures is there, so choosing them makes sense, even in the menus before any level has loaded them.
bool SurfacePictures_ReliefCouldRun();

// Whether the walls in the last drawing of the pictures came from the fixed buffer, and not from the game's list.
bool SurfacePictures_LastDrawWasFromBuffer();

// Whether the relief pictures and what draws them are all there, so that asking for relief really would draw it.
bool SurfacePictures_ReliefCanRun();

// Gives the pictures back. The graphics card holds them, so they go whenever the device resets, and are made again after it.
void SurfacePictures_Release();

// Draws the frame's solid polygons into the pictures. depthPicture is where each pixel's distance goes, and it has already been cleared, or
// holds the walls drawn into the pictures so far this frame.
// addToWhatIsThere keeps what the pictures hold and draws over it: the walls of a list drawn early, before the end of the frame, are put in
// first (KeepTheWallsOfAnEarlyDrawing, d3d_render.cpp), and every later drawing of the frame adds its own. Without it the pictures start empty.
// worldAxes holds the world's three directions in the light list's space, three numbers each.
// marchWanted asks for the walk through the depth maps, which is the Relief map lighting: see reliefMarch.fxh. It needs reliefWanted, and it leaves the fixed buffer out.
// backwards draws the game's list in the opposite order, for the check in static_frame.cpp that finds where polygons tie.
// The caller has set the depth test and the rest of the device up. Says false if nothing was drawn.
bool SurfacePictures_Draw(LPDIRECT3DDEVICE9 device, IDirect3DSurface9 *depthPicture, const float *worldAxes, bool reliefWanted, bool useStatic = false, bool marchWanted = false, bool backwards = false,
                          bool addToWhatIsThere = false);

// Tells the pixel shaders in the card's registers c0 to c3 what reliefMarch.fxh expects there: the world's directions, the depth, and which way the height and the tilt run. With march false the
// depth is 0, so no pixel moves and no depth map is read.
void SurfacePictures_SetReliefConstants(LPDIRECT3DDEVICE9 device, const float *worldAxes, bool march);

// Puts the picture of which way each pixel faces on the screen, for checking by eye. Each direction shows as a colour: red for right, green for
// up and blue for away from the camera, with grey for a normal of zero, and black where there's no surface.
void SurfacePictures_ShowNormals(LPDIRECT3DDEVICE9 device);

// The pictures themselves, for a shader to read. Which way each pixel faces, and its texture's colour.
// Draws only the level's walls that are in the fixed buffer into the three pictures, in their final colours, for comparing the two ways of drawing them. A depth
// buffer of its own has to be set, with depth writes on. fromBuffer picks the way. See CompareSceneRoutes in d3d_render.cpp.
bool SurfacePictures_DrawWalls(LPDIRECT3DDEVICE9 device, IDirect3DSurface9 *depthPicture, bool fromBuffer);

// The picture of the surfaces' normals; NULL when it is not made
IDirect3DTexture9 *SurfacePictures_Normal();
// The picture of the surfaces' texture colours; NULL when it is not made
IDirect3DTexture9 *SurfacePictures_Colour();

// The pixel shader the last drawing of the pictures used, by the name of its file. It depends on the lighting: any lighting that uses maps goes through the relief one.
const char *SurfacePictures_ShaderUsedLast();

#endif
