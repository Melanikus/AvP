// THE GUN WITH THE SUN (added 2026-12-06 for the AvP port; a first look): the game's main vertex shader, vertex.vsh, word for word, under a
// name the game compiles as shader model 3 (win32/shader_model.h: a file whose name starts "light"). Its pixel shader, lightGunSun.psh, needs
// model 3 for the sun's thirty-two look-ups, and a model 3 pixel shader can only follow a model 3 vertex shader. See 3dc/d3d_render.cpp,
// THE SUN ON THE GUN.

#include "vertex.vsh"
