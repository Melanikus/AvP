// A stand-in for the DirectX helper library's header, for the Link with AVP test only. Written 2026-12-06 for the AvP port, as
// tests/level_pictures_test_stubs/d3dx9.h is.
//
// The game's graphics header (avpx/renderer/direct3d9/d3_func.h) includes the real d3dx9.h, which comes from a package the tests don't install. The level
// handle LoadModuleData reads (chunk_load.hpp) reaches that header through TextureManager.h, and uses nothing from it. It only needs these
// names to exist, because the same header declares structures that mention them, so that's all this file provides.

#ifndef module_link_game_test_d3dx9_h
#define module_link_game_test_d3dx9_h

#include <d3d9.h>

struct D3DXMATRIX  { float numbers[16]; };
struct D3DXPLANE   { float a, b, c, d; };
struct D3DXVECTOR3 { float x, y, z; };

struct ID3DXConstantTable;
typedef const char *D3DXHANDLE;

#endif
