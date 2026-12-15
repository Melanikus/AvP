// AvP port by Barry Duncan.
// Modified 2026-11-03 by Melanikus for the AvP port:
//   no longer includes the DirectX SDK's error-text header (our own DxErrorToString replaces it)
// Modified 2026-11-04 by Melanikus for the AvP port:
//   holds the shader for shadow prisms kept between frames
// Modified 2026-11-05 by Melanikus for the AvP port:
//   holds the shader for the shoulder lamp
// Modified 2026-11-06 by Melanikus for the AvP port:
//   the painted lamp's glint has a shader of its own
// Modified 2026-12-06 for the AvP port:
//   the gun and the hands with the sun on them have a shader of their own (d3d_render.cpp, THE SUN ON THE GUN)
#ifdef _WIN32

#ifndef _included_d3_func_h_
#define _included_d3_func_h_

#include <d3d9.h>
#include <d3dx9.h>
#include <stdint.h>
#include "aw.h"
#include <string>
#include <vector>

typedef D3DXMATRIX R_MATRIX;

struct r_VertexBuffer
{
	IDirect3DVertexBuffer9 *vertexBuffer;

	// constructor to ensure above pointer is null
	r_VertexBuffer()
	{
		vertexBuffer = 0;
	}
};

struct r_IndexBuffer
{
	IDirect3DIndexBuffer9 *indexBuffer;
	
	// constructor to ensure above pointer is null
	r_IndexBuffer()
	{
		indexBuffer = 0;
	}
};

typedef IDirect3DTexture9 *r_Texture;    // keep this as pointer type?

typedef IDirect3DVertexDeclaration9 *r_vertexDeclaration;

struct r_VertexShader
{
	bool 			isValid;
	int32_t			refCount;
	IDirect3DVertexShader9	*shader;
	ID3DXConstantTable		*constantTable;
	r_vertexDeclaration		vertexDeclaration;
	std::string 			shaderName;
	std::vector<D3DXHANDLE>	constantsArray;

	r_VertexShader()
	{
		isValid = false;
		refCount = 0;
		shader = 0;
		constantTable = 0;
		vertexDeclaration = 0;
	}
};

struct r_PixelShader
{
	bool			isValid;
	int32_t			refCount;
	IDirect3DPixelShader9	*shader;
	ID3DXConstantTable		*constantTable;
	std::string 			shaderName;
	std::vector<D3DXHANDLE>	constantsArray;

	r_PixelShader()
	{
		isValid = false;
		refCount = 0;
		shader = 0;
		constantTable = 0;
	}
};

#include "VertexBuffer.h"
#include "IndexBuffer.h"
#include "ShaderManager.h"
#include "VertexDeclaration.h"
#include "TextureManager.h"

/*
  Direct3D globals
*/

/*
 *	Pre-DX8 vertex format
 *	taken from http://www.mvps.org/directx/articles/definitions_for_dx7_vertex_types.htm
 */

struct D3DLVERTEX
{
	float x;
	float y;
	float z;

	D3DCOLOR color;
	D3DCOLOR specular;

	float u;
	float v;
};

struct ORTHOVERTEX
{
	float x;
	float y;
	float z;

	DWORD colour;

	float u;
	float v;
};

struct PARTICLEVERTEX
{
	float x;
	float y;
	float z;

	DWORD colour;

	float u;
	float v;
};

struct TALLFONT
{
	float x;
	float y;
	float z;

	DWORD colour;

	float u1;
	float v1;

	float u2;
	float v2;
};


struct FMVVERTEX
{
	float x;
	float y;
	float z;

	float u1;
	float v1;        // Texture coordinates 1

	float u2;
	float v2;        // Texture coordinates 2

	float u3;
	float v3;        // Texture coordinates 3
};

struct DECAL_VERTEX
{
	float x;
	float y;
	float z;

	DWORD colour;

	float u;
	float v;
};

struct RHW_VERTEX
{
	float x;
	float y;
	float z;
	float rhw;

	D3DCOLOR color;

	float u;
	float v;
};

// The list of video adapters, MAX_D3D_DRIVERS and D3DDRIVERINFO, with each list's bound, are in d3_enumerate.h (D3D-ENUM-1, 2026-11-14,
// Melanikus (Dietrich))
#include "d3_enumerate.h"

typedef struct D3DInfo
{
	LPDIRECT3D9				lpD3D;
	LPDIRECT3DDEVICE9		lpD3DDevice;
	D3DVIEWPORT9			D3DViewport;
	D3DPRESENT_PARAMETERS	d3dpp;

	// vertex and index buffers
	class VertexBuffer		*mainVB;
	class VertexDeclaration	*surfaceDecl;
	effectID_t				surfaceEffect;
	effectID_t				lightOneEchoEffect;     // the echo mode's one-light shader (3dc/echo_sense.h): made only while the echo sense is on, else kNullEffectID
	effectID_t				lightOneEchoWavesEffect;   // its wave pass, adding the frame's waves up once a pixel: made with it, else kNullEffectID
	class VertexDeclaration	*surfaceReliefDecl;     // these two stay empty with relief pictures off
	effectID_t				surfaceReliefEffect;
	effectID_t				reliefMainEffect;       // the main draw for Relief map. Stays empty if it couldn't be made, and then nothing uses it
	class VertexDeclaration	*skyShipDecl;           // a ship's corners in the sky: its place, its face's outward way, its place on its picture
	class VertexDeclaration	*surfaceStaticDecl;     // the level's fixed buffer: see surface_static.cpp
	effectID_t				surfaceStaticEffect;
	effectID_t				surfaceStaticReliefEffect;
	class VertexDeclaration	*surfaceSceneDecl;      // the same buffer with its baked colours: see static_scene.cpp
	effectID_t				surfaceSceneEffect;
	class VertexDeclaration	*waterDecl;             // AvPx's water on the card: a corner's place in its tile (AvPxWater_DrawOnCard)
	class VertexDeclaration	*waterEdgeDecl;         // the same, and the water's per-corner stream as stream 1 (avpx_water_stream.h; water.vsh, lightWater.vsh)
	effectID_t				waterEffect;            // water.vsh with the main pixel.psh
	effectID_t				lightWaterEffect;       // the water LIT PER PIXEL: lightWater.vsh with lightWater.psh (added 2026-12-05 for the AvP port; AvPxWater_DrawOnCard)
	effectID_t				lightGunSunEffect;      // the gun and the hands WITH THE SUN: lightGun.vsh with lightGunSun.psh, on a frame the sun lights them (added 2026-12-06 for the AvP port; d3d_render.cpp THE SUN ON THE GUN)
	effectID_t				lightWaterSunEffect;    // the same WITH THE SUN: lightWater.vsh with lightWaterSun.psh, on a frame the sun is drawn (added 2026-12-05 for the AvP port)
	class VertexDeclaration	*rainDecl;              // AvPx's rain in the world: a drop's column and fall (AvPxRain_DrawOnCard)
	effectID_t				rainEffect;             // rain.vsh with the main pixel.psh
	effectID_t				fallEffect;             // AvPx's waterfall sheets on the card: waterfall.vsh with the main pixel.psh, on waterDecl (AvPxFall_DrawOnCard)
	effectID_t				surfaceSceneCompareEffect;
	effectID_t				surfaceSceneReplayEffect;
	class VertexDeclaration	*volumeDecl;      // shadow prisms kept between frames: see shadow_volumes.cpp
	effectID_t				volumeEffect;
	class VertexDeclaration	*volumeCutDecl;   // the same, finished each frame from the same cut corners as the walls
	effectID_t				volumeCutEffect;
	effectID_t				lightTotalEffect;
	effectID_t				lightShareEffect;
	effectID_t				lightOneEffect;
	effectID_t				lightLampShineEffect;
	effectID_t				lightSunEffect;      // the sun's light on the screen (3dc/sun_light.h; added 2026-12-05 for the AvP port)
	effectID_t				lightHoleEffect;     // the same when the star is a black hole: lightHole.psh (3dc/sun_light.h; added 2026-12-06 for the AvP port)
	effectID_t				skyBodyEffect;       // a star system's other bodies on the sky, a proof: lightSkyBody.psh (3dc/star_system.h; added 2026-12-08 for the AvP port)
	effectID_t				lensBodyEffect;      // THE PULSAR'S OWN LENS: the pulsar's own picture bent round the hole, lightLensBody.psh (3dc/sun_light.cpp)
	effectID_t				skyPulsarEffect;     // a star system's pulsar on the sky, in every drawing of it: lightSkyPulsar.psh (3dc/sun_light.cpp)
	effectID_t				skyHoleBodyEffect;   // a black hole that is not the map's sun, on the sky: lightSkyHoleBody.psh (3dc/pixel_lights.cpp)
	effectID_t				skyAuroraEffect;     // THE AURORA over a world with a magnetic field, drawn after the star system's bodies: lightSkyAurora.psh (3dc/sun_light.cpp)
	effectID_t				skyEclipseEffect;    // THE ECLIPSE'S LOOK, drawn after the body covering the sun most and any other on its disc: lightSkyEclipse.psh (3dc/pixel_lights.cpp)
	effectID_t				skyShipEffect;       // A LEVEL'S SHIPS IN THE SKY, each a model drawn on the sky: lightSkyShip.vsh and .psh (3dc/sun_light.cpp DrawTheShips)
	effectID_t				sunDepthEffect;      // the sun's shadow picture, drawn from the level's fixed buffer
	class IndexBuffer		*mainIB;

	class VertexBuffer		*orthoVB;
	class IndexBuffer		*orthoIB;

	class VertexBuffer		*particleVB;
	class IndexBuffer		*particleIB;

	class VertexBuffer		*decalVB;
	class IndexBuffer		*decalIB;

	// effect manager to handle shaders
	class EffectManager		*effectSystem;

	// shader IDs
	effectID_t				mainEffect;
	effectID_t				debugNormalsEffect;   // the normals view (3dc/debug_view.h), kNullEffectID when its shaders aren't there
	effectID_t				shadowBlurEffect;
	effectID_t				decalEffect;
	effectID_t				orthoEffect;
	effectID_t				shoulderLampEffect;
	effectID_t				tallTextEffect;
	effectID_t				fmvEffect;
	effectID_t				particleEffect;
	effectID_t				rhwEffect;

	// vertex declarations
	class VertexDeclaration		*mainDecl;
	class VertexDeclaration		*orthoDecl;
	class VertexDeclaration		*decalDecl;
	class VertexDeclaration		*fmvDecl;
	class VertexDeclaration		*tallTextDecl;
	class VertexDeclaration		*particleDecl;
	class VertexDeclaration		*rhwDecl;

	// matrices
	D3DXMATRIX matOrtho;
	D3DXMATRIX matProjection;
	D3DXMATRIX matAlienWeaponProjection;
	D3DXMATRIX matView;
	D3DXMATRIX matIdentity;
	D3DXMATRIX matViewPort;

	D3DXPLANE  frustumPlanes[6];

	// enumeration
	uint32_t				NumDrivers;
	uint32_t				CurrentDriver;
	int32_t					CurrentVideoMode;
	D3DDRIVERINFO			Driver[MAX_D3D_DRIVERS];
	uint32_t				CurrentTextureFormat;
	uint32_t				NumTextureFormats;

	bool					supportsShaders;
	bool					supportsDynamicTextures;

	uint32_t				fieldOfView;
	float					aspectRatio;
} D3DINFO;

extern D3DINFO d3d;

// frustum cull test
struct Sphere_t
{
	D3DXVECTOR3 position;
	float radius;
};

uint32_t XPercentToScreen(float percent);
uint32_t YPercentToScreen(float percent);

uint32_t R_GetScreenWidth();

extern texID_t NO_TEXTURE;
extern texID_t MISSING_TEXTURE;

#define RGB_MAKE D3DCOLOR_XRGB

#define SAFE_DELETE(p) { delete (p); (p) = 0; }
#define SAFE_RELEASE(p) { if ( (p) ) { (p)->Release(); (p) = 0; } }

#endif /* ! _included_d3_func_h_ */

#endif /* ifdef WIN32 */
