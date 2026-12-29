// THE GUN WITH THE SUN: the game's main vertex shader, vertex.vsh, word for word, under a name the game compiles as shader model 3
// (avpx/renderer/direct3d9/shader_model.h: a file whose name starts "light"). Its pixel shader, lightGunSun.psh, needs model 3 for the sun's
// thirty-two look-ups, and a model 3 pixel shader can only follow a model 3 vertex shader. See avpx/renderer/shared/d3d_render.cpp,
// THE SUN ON THE GUN.

#include "vertex.vsh"
