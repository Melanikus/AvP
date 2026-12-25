// renderStates.h: the names of the settings the game asks the card for (how a polygon mixes with what is there, how a picture is read, whether depth is written) and the record
// that keeps them, which every renderer answers (render_gl_states.cpp has OpenGL's, avpx/renderer/direct3d9/d3_func.cpp Direct3D 9's).
// WITHOUT IT the game's files that only need these names would have to include a renderer's own header. READ FIRST: RENDERSTATES.
//
// Modified 2026-11-05 for the AvP port:
//   a way of blending that brightens what's already there, for the shoulder lamp
#ifndef _RenderStates_h_
#define _RenderStates_h_

/*
 * moved these from d3_func.h to here as an effort to keep the d3d stuff out of .c files. These aren't
 * DirectX specific so didn't need to be there anyway, and any files such as decal.c and particl.c will
 * be fine just including this file.
 */
enum TRANSLUCENCY_TYPE
{
	TRANSLUCENCY_OFF,
	TRANSLUCENCY_NORMAL,
	TRANSLUCENCY_INVCOLOUR,
	TRANSLUCENCY_COLOUR,
	TRANSLUCENCY_GLOWING,
	TRANSLUCENCY_DARKENINGCOLOUR,
	TRANSLUCENCY_BRIGHTEN,   // what's there times one and a bit: dark stays dark and black stays black
//	TRANSLUCENCY_JUSTSETZ,
	TRANSLUCENCY_NOT_SET,
	NUM_TRANSLUCENCY_TYPES
};

// How a stage's picture is read between its pixels: smooth or blocky
enum FILTERING_MODE_ID
{
	FILTERING_BILINEAR_OFF,
	FILTERING_BILINEAR_ON,
	FILTERING_NOT_SET,
	NUM_FILTERING_TYPES
};

// What a picture does past its edges: holds its last pixel or repeats
enum TEXTURE_ADDRESS_MODE
{
	TEXTURE_CLAMP,
	TEXTURE_WRAP,
	NUM_TEXTURE_ADDRESS_MODES
};

// Whether a polygon writes its depth
enum ZWRITE_ENABLE
{
	ZWRITE_DISABLED,
	ZWRITE_ENABLED
};

// The card's settings the game keeps a record of: the way of mixing, each stage's filtering and edges, depth writes, fog and wire frame
typedef struct
{
	enum TRANSLUCENCY_TYPE		TranslucencyMode;
	enum FILTERING_MODE_ID		FilteringMode[8];
	enum TEXTURE_ADDRESS_MODE	TextureAddressMode[8];
	enum ZWRITE_ENABLE			ZWriteEnable;
	int FogDistance;
	unsigned int FogIsOn :1;
	unsigned int WireFrameModeIsOn :1;

// The type's name: the record of the card's settings
} RENDERSTATES;

#endif
